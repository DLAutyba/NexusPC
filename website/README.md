# NexusPC Project Hub — Cloudflare Pages Direct Upload

This bundle updates the **existing NexusPC website** while preserving its original design, documentation, roadmap/history section, archive browser, and all 47 previous archive files. The public catalog now contains 50 unique downloadable ZIPs.

## Current published source packages

- Windows / ZCode **1.7.0 Source pre-release**. This is source code, not a prebuilt EXE.
- Linux **0.7.1 Beta source**.
- Linux **0.7.1 Release Package**, containing the source ZIP, validation report and SHA-256 manifest. It is not a compiled binary release.
- Protocol Kit **0.2.1** remains a contract draft and is not a production Relay or connected desktop feature.

The site deliberately separates static/source checks from native build, GUI/runtime and Telegram end-to-end testing. Read `docs/reports/NexusPC_Status_2026-12-01_RU.md` before treating a branch as stable.

## Deploy to the existing Cloudflare Pages project

1. Open Cloudflare Dashboard → **Workers & Pages** → the existing NexusPC Pages project.
2. Start a new production deployment for the Direct Upload project.
3. Upload this ZIP as the static assets bundle.
4. Deploy and check the production URL on desktop and a phone.

The ZIP root contains `index.html`, `assets/`, `archive/` and `docs/`. No npm install, build command or server is required for Direct Upload.

## Important

- This is a **Direct Upload** bundle. It updates the hosted static website only; it does not commit changes to GitHub.
- Do not use this ZIP as the output bundle for a Git-integrated Pages project. For Git integration, keep `website-src/` (template, CSS, data and app JavaScript) synchronized with the generated `website/index.html`; the repository import package now includes these source inputs.
- All previous 47 archive entries are retained. The three current packages are added under `archive/` and are SHA-256/CRC checked.
- Mobile CSS has dedicated tablet/phone layouts, readable navigation labels, visible GitHub access and larger body text. Automated static and JavaScript checks were run; manual testing on physical Android/iOS devices is still required.
