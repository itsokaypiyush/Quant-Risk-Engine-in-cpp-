FROM python:3.12-slim-bookworm AS bridge
WORKDIR /app
COPY api/price_windows.py api/stage_sample.py api/
COPY data/sample_prices.csv data/
RUN python -B api/stage_sample.py snapshot && \
    python -B api/price_windows.py snapshot/sample.db snapshot/sessions.json --describe > profile.json
USER 65534:65534
ENTRYPOINT ["python", "-B", "api/price_windows.py", "snapshot/sample.db", "snapshot/sessions.json"]

FROM node:24-bookworm-slim AS checks
WORKDIR /app
COPY web/tests tests/
COPY web/app/analytics.ts web/app/reports.ts app/
USER node
CMD ["node", "--test", "tests/analytics.test.mjs", "tests/reports.test.mjs"]

FROM node:24-bookworm-slim AS builder
WORKDIR /app
ENV NEXT_TELEMETRY_DISABLED=1
COPY web/package.json web/package-lock.json ./
RUN npm ci --no-fund --no-audit
COPY web/tsconfig.json web/next.config.mjs ./
COPY web/app app/
RUN npm run typecheck
COPY --from=bridge /app/profile.json /tmp/profile.json
ARG PROFILE=sqlite
RUN case "$PROFILE" in sqlite) export NEXT_PUBLIC_RISKFORGE_SNAPSHOT="$(cat /tmp/profile.json)" ;; fixture) ;; *) exit 1 ;; esac && \
    RISKFORGE_STANDALONE=1 npm run build

FROM node:24-bookworm-slim AS dashboard
WORKDIR /app
ENV NODE_ENV=production NEXT_TELEMETRY_DISABLED=1 HOSTNAME=0.0.0.0 PORT=3000
COPY --from=builder /app/.next/standalone ./
COPY --from=builder /app/.next/static ./.next/static
USER node
EXPOSE 3000
CMD ["node","server.js"]
