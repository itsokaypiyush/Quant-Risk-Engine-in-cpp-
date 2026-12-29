export const revision = process.env.RISKFORGE_TEST_REVISION ?? "sample-v1";

export function requestHeaders() {
  const token = process.env.RISKFORGE_TEST_TOKEN;
  if (token && process.env.RISKFORGE_TEST_URL !== "http://127.0.0.1:3000/api") {
    throw new Error("Release credentials require the isolated dashboard endpoint.");
  }
  return {
    "Content-Type": "application/json",
    ...(token ? { Authorization: "Bearer " + token } : {}),
  };
}
