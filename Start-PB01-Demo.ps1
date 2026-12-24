$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!(Get-NetTCPConnection -LocalPort 1882 -State Listen -ErrorAction SilentlyContinue)){
 Start-Process node.exe -ArgumentList @("$env:APPDATA\npm\node_modules\node-red\red.js",'-u','demo','-s','demo/settings.js') -WindowStyle Hidden -RedirectStandardOutput demo/server.log -RedirectStandardError demo/err.log
 Start-Sleep 5
}
(Invoke-WebRequest http://127.0.0.1:1882/dashboard/page1 -UseBasicParsing).StatusCode

