@echo off
setlocal
"%~dp0..\DiscordDirect.exe" %*
exit /b %ERRORLEVEL%
