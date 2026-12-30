@echo off
setlocal
cd /d "%~dp0" || exit /b 1
where node.exe >nul 2>&1 || goto missing
where npm.cmd >nul 2>&1 || goto missing
if not exist "node_modules\node-red\red.js" (
  call npm.cmd ci --ignore-scripts
  if errorlevel 1 goto failed
)
node.exe KetNoi.js
if errorlevel 1 goto failed
start "" /b node.exe -e "const url='http://127.0.0.1:1882/dashboard/page5';let count=0;async function check(){try{const r=await fetch(url,{signal:AbortSignal.timeout(1500)});if(r.ok){require('node:child_process').execFile('rundll32.exe',['url.dll,FileProtocolHandler',url]);return}}catch{}if(++count<60)setTimeout(check,1000);else console.log('Open '+url+' when ready.')} check()"
call npm.cmd start
if errorlevel 1 goto failed
exit /b 0
:missing
echo Install Node.js 22 or later from https://nodejs.org/
:failed
pause
exit /b 1
