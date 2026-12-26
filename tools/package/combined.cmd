@echo off
rem The kit's now (DEPLOY.md, 4): this only starts it, from the hub's folder.
cd /d "%~dp0\..\.." && extern\re-kit\tools\package\combined.cmd %*
