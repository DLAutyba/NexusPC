param(
    [string]$MockPath = "build-test/bin/mocktg.exe",
    [int]$Port = 18091
)
$ErrorActionPreference = "Stop"
$mock = (Resolve-Path $MockPath).Path
$dataDir = Join-Path $env:RUNNER_TEMP "NexusPC-MockTelegram-Smoke"
if (Test-Path $dataDir) { Remove-Item $dataDir -Recurse -Force }
New-Item -ItemType Directory -Force $dataDir | Out-Null
$proc = Start-Process -FilePath $mock -ArgumentList @("$Port", $dataDir) -PassThru -WindowStyle Hidden
$base = "http://127.0.0.1:$Port"
try {
    $deadline = (Get-Date).AddSeconds(15)
    $me = $null
    while ((Get-Date) -lt $deadline -and !$me) {
        try { $me = Invoke-RestMethod -Uri "$base/botTEST123:mockbot/getMe" -TimeoutSec 3 }
        catch { Start-Sleep -Milliseconds 250 }
    }
    if (!$me -or $me.result.username -ne "nexus_mock_bot") { throw "Mock getMe smoke test failed" }

    $webhook = Invoke-RestMethod -Uri "$base/botTEST123:mockbot/getWebhookInfo" -TimeoutSec 5
    if (!$webhook.ok -or $webhook.result.url -ne "") { throw "Mock getWebhookInfo smoke test failed" }

    $payload = @{ chat_id = 123; text = "CI smoke" } | ConvertTo-Json -Compress
    $sent = Invoke-RestMethod -Method Post -Uri "$base/botTEST123:mockbot/sendMessage" `
        -ContentType "application/json" -Body $payload -TimeoutSec 5
    if (!$sent.ok) { throw "Mock sendMessage response was not ok" }

    $outbox = Join-Path $dataDir "outbox.jsonl"
    $deadline = (Get-Date).AddSeconds(5)
    while (!(Test-Path $outbox) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 100 }
    if (!(Test-Path $outbox) -or !(Get-Content $outbox -Raw).Contains('"type":"sendMessage"')) {
        throw "Mock did not record sendMessage in outbox"
    }

    New-Item -ItemType File -Path (Join-Path $dataDir "fail_next") -Force | Out-Null
    $got502 = $false
    try { Invoke-RestMethod -Uri "$base/botTEST123:mockbot/getUpdates" -TimeoutSec 5 | Out-Null }
    catch {
        $status = 0
        if ($_.Exception.Response) { $status = [int]$_.Exception.Response.StatusCode }
        $got502 = ($status -eq 502)
    }
    if (!$got502) { throw "Mock fail_next did not produce HTTP 502" }

    Write-Host "PASS: mock getMe, getWebhookInfo, sendMessage/outbox, and one-shot HTTP 502"
}
finally {
    if ($proc -and !$proc.HasExited) { Stop-Process -Id $proc.Id -Force }
    Remove-Item $dataDir -Recurse -Force -ErrorAction SilentlyContinue
}
