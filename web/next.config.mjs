const port = Number(process.env.RISKFORGE_API_PORT ?? 8080);
if (!Number.isInteger(port) || port < 1 || port > 65535) throw new Error("Invalid local API port");
/** @type {import("next").NextConfig} */
const config = {
  ...(process.env.RISKFORGE_STANDALONE === "1" ? { output: "standalone" } : {}),
  turbopack: { root: process.cwd() },
  outputFileTracingRoot: process.cwd(),
  poweredByHeader: false,
  devIndicators: false,
  async rewrites() {
    return ["analyses", "backtests"].map((route) => ({
      source: "/api/v1/" + route,
      destination: "http://127.0.0.1:" + port + "/api/v1/" + route,
    }));
  },
};

export default config;
