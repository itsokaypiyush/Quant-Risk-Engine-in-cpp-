"""Build local synthetic images, verify a candidate, and restore the baseline."""
import argparse
from contextlib import ExitStack
from datetime import datetime, timezone
import http.client
import json
import os
from pathlib import Path
import re
import secrets
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
REQUEST = dict(start="2024-11-25", end="2025-11-24", confidence=.95,
               weights=dict(TECH=.4, BANK=.25, ENERGY=.2, INDEX=.15))
CASES = {"analyses": dict(config={"evt_threshold": .01, "paths": 10000}),
         "backtests": dict(model="historical", window=60)}


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def docker(*args, env=None):
    return subprocess.check_output(["docker", *args], cwd=ROOT, env=env,
                                   text=True, timeout=90).strip()


def build(out):
    images = {}
    for name, options in [
        ("api", ["-f", "api/Dockerfile"]),
        ("bridge", ["-f", "release/Dockerfile", "--target", "bridge"]),
        ("checks", ["-f", "release/Dockerfile", "--target", "checks"]),
        ("fixture", ["-f", "release/Dockerfile", "--build-arg", "PROFILE=fixture"]),
        ("dashboard", ["-f", "release/Dockerfile", "--build-arg", "PROFILE=sqlite"]),
    ]:
        path = out / (name + ".id")
        subprocess.run(["docker", "build", *options, "--iidfile", str(path), "."],
                       cwd=ROOT, check=True, timeout=1200)
        images[name] = path.read_text().strip()
    (out / "images.json").write_text(json.dumps(images, indent=2))
    return images


def start(stack, images, staged, port=0):
    user, provider = secrets.token_hex(32), secrets.token_hex(32)

    def run(name, variables, *options, command=()):
        image = images[name]
        check(re.fullmatch("sha256:[a-f0-9]{64}", image), "Expected a local image ID")
        flags = [part for key in variables for part in ("-e", key)]
        cid = docker("run", "-d", "--pull=never", "--read-only", "--cap-drop=ALL",
                     "--security-opt=no-new-privileges", "--tmpfs", "/tmp:rw,nosuid,size=64m",
                     *flags, *options, image, *command, env={**os.environ, **variables})
        check(re.fullmatch("[a-f0-9]{64}", cid), "Unexpected container ID")
        stack.callback(docker, "rm", "-f", cid)
        return cid

    auth = {"RISKFORGE_USER_TOKENS": user}
    service = {"RISKFORGE_PROVIDER_TOKEN": provider}
    api = run("api", {**auth, **(service if staged else {})},
              "-p", f"127.0.0.1:{port or ''}:3000", "--entrypoint", "./riskforge_api",
              command=("--staging", "8090", "synthetic") if staged else ())
    network = "container:" + api
    if staged:
        run("bridge", service, "--network", network)
    run("dashboard" if staged else "fixture", {}, "--network", network,
        "-e", "HOSTNAME=0.0.0.0")
    address = docker("port", api, "3000/tcp")
    check(re.fullmatch(r"127\.0\.0\.1:\d+", address), "Unexpected port binding")
    return int(address.split(":")[1]), user, network


def check_frontend(images, network, token, revision):
    image = images["checks"]
    check(re.fullmatch("sha256:[a-f0-9]{64}", image), "Expected a local checks image")
    env = dict(RISKFORGE_TEST_TOKEN=token, RISKFORGE_TEST_REVISION=revision,
               RISKFORGE_TEST_URL="http://127.0.0.1:3000/api")
    flags = [part for key in env for part in ("-e", key)]
    output = docker("run", "--rm", "--pull=never", "--network", network, "--read-only",
                    "--cap-drop=ALL", "--security-opt=no-new-privileges", *flags, image,
                    env={**os.environ, **env})
    check(re.search(r"(?:skipped|skip) 0\b", output), "Frontend integration tests skipped")


def fetch(port, path, body=None, token=None):
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=12)
    try:
        headers = {"Content-Type": "application/json"}
        if token:
            headers["Authorization"] = "Bearer " + token
        conn.request("POST" if body else "GET", path, json.dumps(body) if body else None, headers)
        response = conn.getresponse()
        return response.status, response.read()
    finally:
        conn.close()


def verify(port, token, staged, repeats):
    deadline = time.monotonic() + 40
    while True:
        try:
            status, html = fetch(port, "/")
            if status == 200 and b"RiskForge" in html:
                break
        except (OSError, http.client.HTTPException):
            pass
        check(time.monotonic() < deadline, "Dashboard did not become ready")
        time.sleep(.3)
    results, timings = {}, {}
    revision = None
    for route, extra in CASES.items():
        path = "/api/v1/" + route
        body = {**REQUEST, **extra}
        check(fetch(port, path, body)[0] == 401, "Missing access control")
        samples = []
        for i in range(repeats + 1):
            if revision:
                body["revision"] = revision
            before = time.perf_counter()
            status, raw = fetch(port, path, body, token)
            elapsed = (time.perf_counter() - before) * 1000
            check(status == 200, f"{route} failed with HTTP {status}")
            data = json.loads(raw)
            pin = data.pop("revision")
            check(data["source"] == "synthetic" and data["observations"] == 261, "Wrong dataset")
            check(pin == revision or revision is None, "Snapshot changed")
            check(re.fullmatch("sqlite-[a-f0-9]{64}", pin) if staged else pin == "sample-v1",
                  "Wrong profile")
            revision = pin
            if i:
                check(data == results[route], "Non-repeatable response")
                samples.append(elapsed)
            else:
                results[route] = data
        timings[route] = {"median_ms": round(statistics.median(samples), 2),
                          "max_ms": round(max(samples), 2), "runs": repeats}
    check(len(results["analyses"]["returns"]) == 261, "Unexpected return count")
    scripts = set(re.findall(rb'<script[^>]+src="(/_next/static/[^"]+\.js)"', html))
    check(scripts, "No dashboard scripts loaded")
    bundles = b"".join(fetch(port, url.decode())[1] for url in scripts)
    pins = set(re.findall(rb"sqlite-[0-9a-f]{64}", bundles))
    check(pins == ({revision.encode()} if staged else set()), "Dashboard revision mismatch")
    replay = results["backtests"]
    check(len(replay["forecasts"]) == 201 and replay["exceedances"] == 10, "Unexpected backtest")
    return results, {"revision": revision, "timings": timings}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--images", type=Path, help="Reuse a trusted local images.json")
    args = parser.parse_args()
    (ROOT / "build").mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="rehearsal-", dir=ROOT / "build"))
    print("Evidence directory", out, flush=True)
    images = json.loads(args.images.read_text()) if args.images else build(out)
    report = {"utc": datetime.now(timezone.utc).isoformat(), "images": images}
    port = 0

    def exercise(name, staged=False):
        nonlocal port
        with ExitStack() as stack:
            port, token, network = start(stack, images, staged, port)
            values, report[name] = verify(port, token, staged, 8 if staged else 1)
            check_frontend(images, network, token, report[name]["revision"])
            report[name]["frontend"] = "passed"
            print(name, report[name], flush=True)
            return values

    baseline = exercise("baseline")
    try:
        check(exercise("candidate", True) == baseline, "Candidate diverged from fixture")
    finally:
        check(exercise("restored") == baseline, "Rollback diverged from baseline")
    report["result"] = "passed"
    (out / "report.json").write_text(json.dumps(report, indent=2))
    print("Synthetic release rehearsal passed")


if __name__ == "__main__":
    main()
