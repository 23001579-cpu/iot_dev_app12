@echo off
setlocal
cd /d "%~dp0" || exit /b 1
where node.exe >nul 2>&1 || goto missing
where npm.cmd >nul 2>&1 || goto missing
if not exist "node_modules\node-red\red.js" (
  call npm.cmd ci --ignore-scripts
  if errorlevel 1 goto failed
)
if not exist ".runtime\v7" mkdir ".runtime\v7"
if not exist ".runtime\v7\flows.json" (
  copy /y "node-red\Dashboard.json" ".runtime\v7\flows.json" >nul
  if errorlevel 1 goto failed
)
echo Node-RED V7: http://127.0.0.1:1882/
echo Dashboard:   http://127.0.0.1:1882/dashboard/page1
echo Use your existing MQTT broker. Keep this window open.
node.exe node_modules\node-red\red.js -u ".runtime\v7" -s "node-red\settings-v7.js"
if errorlevel 1 goto failed
exit /b 0
:missing
echo Install Node.js 22 and npm.
:failed
pause
exit /b 1
