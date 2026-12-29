# RiskForge Phase 14 · synthetic release rehearsal

This exercise packages and checks the application on a local Docker engine.
It uses synthetic data only. It does not push images, deploy a hosted service,
modify an existing stack or approve release.

## Run from the repository root

Use Python 3.10+ and a local Linux-container Docker engine with BuildKit.
The initial build needs registry, npm and compiler dependency access. Check
that your Docker context points to the intended local machine.

```powershell
docker context show
python -B release/rehearse.py
```

The runner prints a unique directory under build. Save its images.json and
report.json with the reviewed commit. To replay the exact local image IDs
while they remain available, pass the path to the trusted images.json file.

```powershell
python -B release/rehearse.py --images build/rehearsal-EXAMPLE/images.json
```

Do not use manifests from untrusted sources. Rebuilds can resolve different
base images. The manifest pins the locally built outputs for this rehearsal.
The Ubuntu CI job runs the same exercise after CTest. No credentials or
registry publishing permissions are needed.

## Checks and rollback

1. The runner builds the native API, price bridge, two standalone dashboard
   profiles and a frontend test image. The browser profiles use the original
   CSV revision and a SQLite snapshot built from the same CSV.
2. It starts a protected CSV baseline with a fresh random test token. Only
   the dashboard is published on a dynamically selected loopback port.
   The API and bridge share its network namespace. Each stack uses disposable
   credentials, read-only container filesystems and unprivileged users.
3. It replaces the baseline with the SQLite candidate on the same port.
   The candidate uses a separate price-service credential. The runner checks
   the HTML, bundled revision, unauthorized responses, analysis and backtest
   through the Next.js proxy. It runs the frontend tests including the two
   API checks against each stack. No browser automation runs inside this script.
4. The runner compares the complete response bodies after removing the
   intentional revision difference. A default portfolio must give 261 returns,
   201 historical forecasts and 10 exceedances.
5. Once a baseline succeeds, the runner attempts restoration even if the
   candidate fails. It starts the original images on the same port, reruns the
   checks, compares results and removes its own containers. Any failed check
   returns a nonzero exit. Only a fully successful run writes report.json.

To test failure handling, make a copy of images.json and replace the dashboard
ID with the fixture ID in that copy. Replay it. Expect a dashboard revision
mismatch, a successful restored line and nonzero exit. Never edit the original.

## Benchmark scope

The runner uses the four default synthetic holdings over 2024-11-25 through
2025-11-24 at 95% confidence. It measures a 10,000-path analysis and a
60-observation historical backtest. After one warm-up per route it records
eight sequential requests to the candidate. Times include HTTP, the dashboard
proxy, provider, engine and response transfer. The median and maximum are
local observations only. No service-level target has been agreed.

## Before a hosted release

- Piyush reviews the branch, checks [the market handoff](STAGING.md) and
  confirms price rights, session dates, adjustment policy and replay.
- Agree on [production access controls](ACCESS.md), retention and operations.
  Complete load tests on the intended host with agreed traffic and latency limits.
- Verify the exact candidate on Windows and Linux, review dependency provenance,
  and record immutable image digests, deployment settings and snapshot IDs.
- Rehearse restoring the last approved **market** stack with matching data
  and credentials. The CSV rollback here only exercises a local profile change.
  A production outage must never silently switch users to synthetic prices.
- Obtain review and explicit approval before publishing or directing traffic.
