import "./styles.css";
import "./analytics.css";
import "./reports.css";
import type { Metadata } from "next";

export const metadata: Metadata = {
  title: "RiskForge · Portfolio analytics",
  description: "Explore portfolio risk and test forecasts using a pinned price snapshot.",
};

export default function Layout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="en">
      <body>{children}</body>
    </html>
  );
}
