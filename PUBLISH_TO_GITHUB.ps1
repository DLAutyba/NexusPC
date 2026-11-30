$ErrorActionPreference = 'Stop'
$RepoUrl = 'https://github.com/DLAutyba/NexusPC.git'
$Workspace = Join-Path $env:TEMP ("NexusPC-publish-" + [guid]::NewGuid().ToString('N'))

Set-Location -LiteralPath $PSScriptRoot
Write-Host ''
Write-Host 'NexusPC - publish curated repository' -ForegroundColor Cyan
Write-Host '------------------------------------'

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    Write-Host 'Git was not found. Install Git for Windows from https://git-scm.com/download/win and run this script again.' -ForegroundColor Red
    exit 1
}
if (-not (Get-Command python -ErrorAction SilentlyContinue)) {
    Write-Host 'Python 3 is required for repository validation. Install Python and run this script again.' -ForegroundColor Red
    exit 1
}

Write-Host '[1/5] Checking generated website...' -ForegroundColor Cyan
& python (Join-Path $PSScriptRoot 'scripts/build_website.py') --check
if ($LASTEXITCODE -ne 0) { throw 'Website build check failed. Do not publish an invalid bundle.' }
& python (Join-Path $PSScriptRoot 'scripts/validate_repository.py')
if ($LASTEXITCODE -ne 0) { throw 'Repository validation failed. Do not publish.' }

Write-Host '[2/5] Cloning the destination repository...' -ForegroundColor Cyan
& git clone $RepoUrl $Workspace
if ($LASTEXITCODE -ne 0) { throw 'Could not clone DLAutyba/NexusPC. Check internet access and GitHub sign-in.' }

Write-Host '[3/5] Preparing the main branch...' -ForegroundColor Cyan
$mainRef = (& git -C $Workspace ls-remote --heads origin main 2>&1 | Out-String).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not inspect remote main branch.' }
if ($mainRef) {
    & git -C $Workspace fetch origin main
    if ($LASTEXITCODE -ne 0) { throw 'Could not fetch origin/main.' }
    & git -C $Workspace checkout -B main origin/main
    if ($LASTEXITCODE -ne 0) { throw 'Could not check out origin/main.' }
} else {
    # The GitHub repository is empty: set the unborn branch to main without inventing a commit.
    & git -C $Workspace symbolic-ref HEAD refs/heads/main
    if ($LASTEXITCODE -ne 0) { throw 'Could not initialise the main branch in the temporary clone.' }
}

Write-Host '[4/5] Copying project files...' -ForegroundColor Cyan
& robocopy $PSScriptRoot $Workspace /E /XD '.git' '.github\\workflows\\_local' /XF 'desktop.ini' 'Thumbs.db'
$copyCode = $LASTEXITCODE
if ($copyCode -ge 8) { throw "Robocopy failed with exit code $copyCode." }

# Commit identity is scoped to this temporary checkout only.
if (-not ((& git -C $Workspace config user.name 2>$null) | Out-String).Trim()) {
    & git -C $Workspace config user.name 'DLAutyba'
}
if (-not ((& git -C $Workspace config user.email 2>$null) | Out-String).Trim()) {
    & git -C $Workspace config user.email '155335286+DLAutyba@users.noreply.github.com'
}

& git -C $Workspace add --all
if ($LASTEXITCODE -ne 0) { throw 'git add failed.' }
$status = (& git -C $Workspace status --porcelain | Out-String).Trim()
if ($status) {
    & git -C $Workspace commit -m 'Publish curated NexusPC project baseline'
    if ($LASTEXITCODE -ne 0) { throw 'git commit failed.' }
} else {
    Write-Host 'Remote repository already matches this package; no new commit is needed.' -ForegroundColor Yellow
}

Write-Host '[5/5] Pushing main to GitHub...' -ForegroundColor Cyan
& git -C $Workspace push -u origin main
if ($LASTEXITCODE -ne 0) {
    Write-Host 'Push failed. No force-push was attempted. Check GitHub access and the error above.' -ForegroundColor Red
    Write-Host "Temporary checkout retained at: $Workspace" -ForegroundColor Yellow
    exit $LASTEXITCODE
}

Write-Host ''
Write-Host 'NexusPC repository published successfully.' -ForegroundColor Green
Write-Host 'Repository: https://github.com/DLAutyba/NexusPC' -ForegroundColor Green
Write-Host 'Next: create a NEW Cloudflare Pages project using Git integration. Read docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md.' -ForegroundColor Green

Remove-Item -LiteralPath $Workspace -Recurse -Force -ErrorAction SilentlyContinue
