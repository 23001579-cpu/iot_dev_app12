$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$url = 'http://127.0.0.1:1882/dashboard/page1'
if (Get-NetTCPConnection -LocalPort 1882 -State Listen -ErrorAction SilentlyContinue) {
    Write-Host "Port 1882 already in use. Check $url"
    exit 1
}
if (!(Test-Path 'node_modules/node-red/red.js')) {
    npm.cmd ci --ignore-scripts
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
Write-Host "Dashboard: $url"
node.exe node-red/start.js
exit $LASTEXITCODE
