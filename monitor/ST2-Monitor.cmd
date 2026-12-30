@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ST2_HTML=%~dp0ST2-Monitor.html"
if not exist "%ST2_HTML%" (
    echo Keep ST2-Monitor.cmd next to ST2-Monitor.html.
    goto failure
)
set "ST2_BROWSER="
for %%B in (
    "%ProgramFiles%\Google\Chrome\Application\chrome.exe"
    "%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe"
    "%LocalAppData%\Google\Chrome\Application\chrome.exe"
    "%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
    "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"
    "%LocalAppData%\Microsoft\Edge\Application\msedge.exe"
) do if not defined ST2_BROWSER if exist "%%~B" set "ST2_BROWSER=%%~B"
if not defined ST2_BROWSER (
    echo For USB, install Google Chrome or Microsoft Edge.
    echo For offline playback, open ST2-Monitor.html in your browser.
    goto failure
)
set "ST2_CHECK="
if /i "%~1"=="--check" set "ST2_CHECK=1"
rem Pass paths as data. Use the regular browser profile and its WebHID permissions.
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $url=([Uri]::new($env:ST2_HTML)).AbsoluteUri; if ($env:ST2_CHECK) { $env:ST2_BROWSER; $url } else { Start-Process -FilePath $env:ST2_BROWSER -ArgumentList ('--app=' + $url) -WindowStyle Normal }"
if not errorlevel 1 exit /b 0
:failure
if /i not "%~1"=="--check" pause
exit /b 1
