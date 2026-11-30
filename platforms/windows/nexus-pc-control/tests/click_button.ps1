# Clicks a button in a top-level window found by title substring (UI Automation).
# Usage: click_button.ps1 -Title "Nexus PC Control" -Button "Да"
param(
    [Parameter(Mandatory=$true)][string]$Title,
    [Parameter(Mandatory=$true)][string]$Button,
    [int]$TimeoutSec = 30
)
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

$deadline = (Get-Date).AddSeconds($TimeoutSec)
while ((Get-Date) -lt $deadline) {
    $root = [System.Windows.Automation.AutomationElement]::RootElement
    $cond = New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::NameProperty, $Title)
    # find any window whose name CONTAINS the title
    $windows = $root.FindAll([System.Windows.Automation.TreeScope]::Children,
                             [System.Windows.Automation.Condition]::TrueCondition)
    $target = $null
    foreach ($w in $windows) {
        if ($w.Current.Name -like "*$Title*") { $target = $w; break }
    }
    if ($target) {
        $btnCond = New-Object System.Windows.Automation.PropertyCondition(
            [System.Windows.Automation.AutomationElement]::NameProperty, $Button)
        $btn = $target.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $btnCond)
        if ($btn) {
            $invoke = $btn.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
            $invoke.Invoke()
            Write-Host "CLICKED: '$Button' in '$($target.Current.Name)'"
            exit 0
        }
    }
    Start-Sleep -Milliseconds 400
}
Write-Host "NOT FOUND: window '$Title' / button '$Button'"
exit 1
