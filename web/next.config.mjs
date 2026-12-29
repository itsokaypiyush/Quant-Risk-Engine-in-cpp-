/** @type {import("next").NextConfig} */
const config = {
  turbopack: { root: process.cwd() },
  outputFileTracingRoot: process.cwd(),
  poweredByHeader: false,
  devIndicators: false,
  async rewrites() {
    return ["analyses", "backtests"].map((route) => ({
      source: "/api/v1/" + route,
      destination: "http://127.0.0.1:8080/api/v1/" + route,
    }));
  },
};

export default config;
