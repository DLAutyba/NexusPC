# Cloudflare Pages — GitHub integration

This project is a static site inside `website/`. The public website does not expose GitHub configuration controls to visitors. The repository is fixed to `DLAutyba/NexusPC` and branch `main`.

## Create the Git-integrated Pages project

1. Keep the existing Direct Upload project online as a fallback.
2. In Cloudflare, open **Workers & Pages** → **Create application** → **Pages** → **Import an existing Git repository**.
3. Authorize the **Cloudflare Workers and Pages** GitHub App. Grant it access to `DLAutyba/NexusPC` only.
4. Select repository `DLAutyba/NexusPC`.
5. Use these build settings:

| Setting | Value |
|---|---|
| Framework preset | None |
| Production branch | `main` |
| Root directory | `/` (repository root) |
| Build command | Leave empty |
| Build output directory | `website` |

6. Start the first deployment. Cloudflare should publish `website/index.html`.
7. Verify the three tabs, quick-start toggles, archive search/filters, all 47 ZIP downloads, and GitHub source links.
8. Only after the new Git-integrated project works, decide whether to move a custom domain to it.

## Important: do not convert the existing Direct Upload project

Cloudflare Pages does not allow an existing Direct Upload project to be switched to Git integration. Create a separate Pages project for the Git integration. The new project will have its own `*.pages.dev` address. Keep the current site until the new deployment passes checks.

## How future updates work

A push to `main` triggers a new deployment automatically. The website output directory remains `website`; application source code and internal documentation outside that directory are not served as public web assets.

## Official documentation

- <https://developers.cloudflare.com/pages/configuration/git-integration/>
- <https://developers.cloudflare.com/pages/configuration/build-configuration/>
- <https://developers.cloudflare.com/pages/configuration/git-integration/github-integration/>
