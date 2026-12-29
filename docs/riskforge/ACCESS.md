# Phase 13 · local access controls

These controls are for isolated loopback testing with synthetic portfolios.
The settings below are provisional. Keep private holdings out of the preview
until identity, transport, audit retention and market rights are approved.

## Configure each process separately

Use a secret manager or a private process launcher to inject random, independent
32-byte values encoded as 64 lowercase hexadecimal characters. Python's
`secrets.token_hex(32)` produces a suitable value. Never put tokens in Git,
command arguments, a URL, a public Next.js variable, screenshots or logs.

| Process | Configuration |
| --- | --- |
| SQLite bridge | Give only this service and the C++ API the same `RISKFORGE_PROVIDER_TOKEN`. |
| Native C++ API | Set `RISKFORGE_USER_TOKENS` to 1–32 distinct personal tokens joined by commas without spaces. Add the provider token when using `--staging`. |
| Next.js | Use the public snapshot metadata and optional port from [staging](STAGING.md). Keep both secret variables out of this process. |
| Browser | Enter just your own personal token on the unlock screen. |

The unconfigured synthetic preview stays anonymous. With a synthetic CSV,
setting the user list alone enables protected testing. For protected SQLite
staging set both credential types on the API and the service token on the
bridge. Market startup refuses missing credentials. The API rejects duplicate
user keys and reuse of the service credential as a personal token.

The browser sends a bearer token to the same-origin analysis and backtest
routes. Sign-out unmounts results and clears the in-memory token. Reloading
also clears it. A 401 locks the view. Sign-out does not invalidate other tabs
or delete downloaded CSV files. The server stores no user portfolios, saved
reports or sessions. All authenticated testers can calculate on the same
configured snapshot. There are no personal data stores or role permissions.
The API creates a separate service request without personal credentials,
weights or limits. Health reports process status and source without a token.

## Limits and auditing

Protected API instances allow 30 handler requests per rolling 60 seconds per
credential across both routes. Failed authentication shares a separate bucket.
The response to an exceeded quota is 429 with a conservative 60-second
Retry-After. Quotas reset on process restart. Existing [workload and input
limits](../../api/README.md) still apply. The bridge is local and has no
distributed rate limiter.

Each protected route handler emits one JSON record to stderr. It contains an
epoch timestamp, server-generated X-Request-ID, numeric process-local slot
(zero for unmatched credentials), route, HTTP status and duration in ms.
The error envelope has a separate diagnostic ID. The audit stream excludes
request bodies, headers, symbols, identifiers supplied by users, and prices.
Transport failures before routing and health probes are outside this stream.
The application creates no audit file. Terminal, process manager and proxy
retention remain operator responsibilities.

## Rotation and verification

1. Stop the old API instance. For provider rotation, stop the bridge too.
2. Replace the affected values in the process launcher. Preserve distinct
   user credentials. Restart the bridge before the API.
3. Verify a retired personal token returns 401 and a replacement can run an
   analysis. A provider mismatch must surface as 503 without sample fallback.
4. Run `ctest --test-dir build -C Release -R RiskForge --output-on-failure`.
   The staging tests use temporary keys, synthetic prices and ephemeral ports.
   They check credential separation, rotation, redaction, quotas and body size.

## Decisions for joint review

Before external access, agree on the identity provider, session expiry and
revocation, role boundaries, encrypted service transport, secret ownership,
shared quotas and overload behavior. Decide who may inspect audit records,
how long to keep them and how to verify deletion. Test these decisions in
an isolated hosted environment before approving release.

Review references include the [OWASP REST Security Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/REST_Security_Cheat_Sheet.html)
and [OWASP Logging Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Logging_Cheat_Sheet.html).
