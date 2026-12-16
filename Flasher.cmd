@echo off
rem Opens the browser flasher (docs/flasher.html) on http://localhost.
cd /d "%~dp0"
where py >nul 2>nul && (py -3 tools\flasher_serve.py %* & goto :eof)
python tools\flasher_serve.py %*
