@echo off
rem The launcher's package on Windows (DEPLOY.md): from a vX.Y.Z tag on the hub's main, built in a clean worktree
rem of its own; then, in build-pkg\dist\windows\:
rem   BattleTech-Launcher-Setup-<v>.exe and BattleTech-Launcher-<v>-win64.zip (and MW3-Rebuild-* copies for older
rem   launchers)                                                  the launcher (the updater takes the Setup); it
rem                                                              downloads each game (docs\launcher.md, Games on
rem                                                              demand). Each game's package is built in its repo.
rem and their SHA256SUMS (extern\re-kit\tools\list\sums.py; again over every platform's files once collected).
rem With an unpacked CEF, the launcher on its web pages (docs\launcher.md, The next launcher): the names
rem BattleTech-Launcher-<v>-windows-setup.exe, -windows.zip and -windows-portable.zip, with no copies by older names.
rem Usage: tools\package\combined.cmd <ref> [<CEF folder>]   e.g. v1.6.1
rem The worktree is build-pkg\main (ours, replaced each run); deps\ is joined into it.
setlocal
cd /d "%~dp0\..\.."
set ROOT=%CD%
set CEF=
if not "%~2"=="" set CEF=%~f2
if "%~1"=="" (echo Usage: tools\package\combined.cmd ^<ref^> & exit /b 2)
set W=%ROOT%\build-pkg
set OUT=%W%\dist\windows
if not exist "%W%" mkdir "%W%"
set DIR=%W%\main
if exist "%DIR%" (
  if exist "%DIR%\deps" rmdir "%DIR%\deps"
  git worktree remove --force "%DIR%" || (echo %DIR% is not a worktree of ours: remove it yourself. & exit /b 1)
)
git worktree prune
git worktree add --detach "%DIR%" %1 >nul || exit /b 1
git -C "%DIR%" submodule update --init --quiet || exit /b 1
if exist "%ROOT%\deps" mklink /J "%DIR%\deps" "%ROOT%\deps" >nul || exit /b 1
for /f "usebackq delims=" %%v in (`git -C "%DIR%" describe --tags --always --dirty`) do echo main: %%v
rem The built-in games catalog is the live one, its badges shipped (DEPLOY.md, step 1): refused otherwise.
python "%DIR%\extern\re-kit\tools\list\check_catalog.py" "%DIR%" || exit /b 1
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%" || exit /b 1

set CEFARG=
if defined CEF set CEFARG="%CEF%"
pushd "%DIR%" || exit /b 1
call tools\windows\package.cmd %CEFARG% || (popd & exit /b 1)
popd
if not defined CEF goto :plain
for %%n in (-setup.exe .zip -portable.zip -setup.update .update) do copy /y "%DIR%\build-win\dist\BattleTech-Launcher-*-windows%%n" "%OUT%\" >nul || exit /b 1
for /d %%d in ("%DIR%\build-win\dist\BattleTech-Launcher-*-windows") do python -I tools\package\next_offer.py measured windows "%%d" "%W%\next-windows.json" "%DIR%\build-win\dist\small-windows.json" "%OUT%" || exit /b 1
python extern\re-kit\tools\list\sums.py "%OUT%" || exit /b 1
dir /b "%OUT%"
exit /b 0
:plain
copy /y "%DIR%\build-win\dist\BattleTech-Launcher-Setup-*.exe" "%OUT%\" >nul || exit /b 1
copy /y "%DIR%\build-win\dist\BattleTech-Launcher-*-win64.zip" "%OUT%\" >nul || exit /b 1
copy /y "%DIR%\build-win\dist\BattleTech-Launcher-*-win64-portable.zip" "%OUT%\" >nul || exit /b 1
rem MW3-Rebuild-* byte copies of the same files, the names 2.2.0 and older (and MW3 alone 1.8.x's launcher) take
rem (tools\package\old_names.txt; DEPLOY.md, What a player downloads); checked once SHA256SUMS lists them.
python -I tools\package\old_names.py "%OUT%" || exit /b 1
python extern\re-kit\tools\list\sums.py "%OUT%" || exit /b 1
python -I tools\package\old_names.py --check "%OUT%" || exit /b 1
dir /b "%OUT%"
exit /b 0
