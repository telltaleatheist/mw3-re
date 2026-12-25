@echo off
rem Builds the launcher's package for players (docs/launcher.md, Games on demand: the launcher downloads each game,
rem so no game is in it): build-win\dist\BattleTech-Launcher-<git describe>-win64\BattleTech\ and its .zip (the folder
rem BattleTech at its top), with mw3launcher.exe, the DLLs it loads (SDL3, the Visual C++ runtime), README.txt,
rem THIRD-PARTY.txt and the libraries' licence files, and the installer BattleTech-Launcher-Setup-<git describe>.exe
rem (Inno Setup, tools\windows\installer.iss). Named BattleTech-Launcher-* from 2.3.0 (MW3-Rebuild-* before; the
rem release also carries old-name copies once, tools\package\combined.cmd, so 2.2.0's updater finds it).
rem Its own build tree, build-win-pkg, configured with MW3_PACKAGE.
rem With an unpacked CEF (the kit's launcher/src/window/CMakeLists.txt says which), the launcher on its web pages
rem (docs/launcher.md, The next launcher): Chromium in BattleTech\chromium-<version>, the pages, and the names
rem -windows-setup.exe, -windows.zip and -windows-portable.zip.
rem Usage: tools\windows\package.cmd [<CEF folder>]
setlocal
set CEF=
if not "%~1"=="" set CEF=%~f1
cd /d "%~dp0\..\.."
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS=%%i
if not defined VS (echo No Visual Studio with the C++ tools found. & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
for /d %%d in (deps\SDL3-3*) do set SDL3_DIR=%CD%\%%d\cmake
rem SDL3_ttf with FreeType 2.14.3, as on the Mac and Linux (tools\windows\build_deps_ttf.cmd; its -VC.zip release's
rem FreeType 2.13.2 draws TTF text a few pixels apart, docs/deps.md).
if not exist deps\ttf\cmake\SDL3_ttfConfig.cmake (echo No deps\ttf: run tools\windows\build_deps_ttf.cmd first. & exit /b 1)
if not exist deps\ttf\share\licenses\freetype-2.14.3\FTL.TXT (echo deps\ttf has no licences: run tools\windows\build_deps_ttf.cmd again. & exit /b 1)
set SDL3_ttf_DIR=%CD%\deps\ttf\cmake
rem The same FreeType for the launcher's RmlUi (linked in, the setup kit's third_party/rmlui).
set Freetype_ROOT=%CD%\deps\ttf
rem The setup kit's archives: a package always reads them.
if not exist deps\archive\lib\archive.lib (echo No deps\archive: run tools\windows\build_deps_archive.cmd first. & exit /b 1)
if not exist deps\archive\share\licenses\libarchive-3.7.9\COPYING (echo deps\archive has no licences: run tools\windows\build_deps_archive.cmd again. & exit /b 1)

set MW3_PKG_STEM=BattleTech-Launcher
set WINDOW=
set TARGETS=mw3launcher
set SUFFIX=-win64
if defined CEF (
  python -I extern\re-kit\tools\window\chromium.py cef windows "%CEF%" || exit /b 1
  set WINDOW=-DREKIT_WINDOW=ON -DREKIT_WINDOW_TEST=OFF "-DCEF_ROOT=%CEF:\=/%"
  set TARGETS=mw3launcher rekit_window_files
  set SUFFIX=-windows
)

rem The build, from scratch each time so the version and the switches are this checkout's.
if exist build-win-pkg rmdir /s /q build-win-pkg
cmake -S . -B build-win-pkg -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl ^
  -DMW3_PACKAGE=ON "-DSDL3_DIR=%SDL3_DIR%" "-DSDL3_ttf_DIR=%SDL3_ttf_DIR%" %WINDOW% || exit /b 1
cmake --build build-win-pkg --target %TARGETS% || exit /b 1

rem The program's own version (CMakeLists.txt: never older than a release).
set /p VER=<build-win-pkg\mw3_version.txt
if not defined VER set VER=dev
set NAME=%MW3_PKG_STEM%-%VER%%SUFFIX%
rem The zip's top folder is BattleTech, the installer's folder name, so a portable copy unpacks as one.
set DIST=build-win\dist\%NAME%\BattleTech
if exist "build-win\dist\%NAME%" rmdir /s /q "build-win\dist\%NAME%"
if exist "build-win\dist\%NAME%.zip" del "build-win\dist\%NAME%.zip"
if exist "build-win\dist\%NAME%-portable.zip" del "build-win\dist\%NAME%-portable.zip"
mkdir "%DIST%\licenses" || exit /b 1

rem The launcher and the DLLs its build copied beside it.
copy /y build-win-pkg\mw3launcher.exe "%DIST%\" >nul || exit /b 1
copy /y build-win-pkg\*.dll "%DIST%\" >nul || exit /b 1
rem The Visual C++ runtime, app-local (a player may not have the redistributable).
for /d %%d in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do (
  for %%f in (msvcp140.dll vcruntime140.dll vcruntime140_1.dll) do if exist "%%d\%%f" copy /y "%%d\%%f" "%DIST%\" >nul
)

rem The read-me, the notices, and each library's own licence files.
copy /y tools\windows\dist\README.txt "%DIST%\" >nul || exit /b 1
rem The launcher's art (assets/launcher/README.md: drawn by code or cut from our screenshots).
mkdir "%DIST%\assets\launcher\ui"
copy /y assets\launcher\ui\* "%DIST%\assets\launcher\ui\" >nul || exit /b 1
copy /y assets\launcher\*.png "%DIST%\assets\launcher\" >nul || exit /b 1
copy /y assets\launcher\font.ttf "%DIST%\assets\launcher\" >nul || exit /b 1
copy /y assets\launcher\font_body.ttf "%DIST%\assets\launcher\" >nul || exit /b 1
copy /y assets\launcher\launcher-settings.json "%DIST%\assets\launcher\" >nul || exit /b 1
copy /y tools\windows\dist\THIRD-PARTY.txt "%DIST%\" >nul || exit /b 1
set KNOWNARG=
if not defined CEF goto :nochromium
rem The window's program with Chromium's files (the kit's rekit_window_files), each checked against the sums the kit
rem names: only those go through the local-path check below.
xcopy /e /i /q /y build-win-pkg\extern\re-kit\launcher\src\window\files "%DIST%" >nul || exit /b 1
set CHROMIUM=
for /d %%d in ("%DIST%\chromium-*") do set CHROMIUM=%%d
if not defined CHROMIUM (echo No chromium folder in the package. & exit /b 1)
set KNOWN=%CD%\build-win\dist\chromium-files.txt
python -I extern\re-kit\tools\window\chromium.py packed windows "%CHROMIUM%" "%CEF%" "%KNOWN%" || exit /b 1
set KNOWNARG=-Known "%KNOWN%"
rem What a launcher that has it needs to know it by (the kit's docs/launcher-window.md, A small update).
for %%d in ("%CHROMIUM%") do python -I extern\re-kit\tools\window\small_update.py list windows "%KNOWN%" %%~nxd "%CHROMIUM%\chromium-files.txt" || exit /b 1
xcopy /e /i /q /y assets\launcher\pages "%DIST%\assets\launcher\pages" >nul || exit /b 1
mkdir "%DIST%\licenses\chromium" || exit /b 1
copy /y "%CEF%\LICENSE.txt" "%DIST%\licenses\chromium\" >nul || exit /b 1
copy /y "%CEF%\CREDITS.html" "%DIST%\licenses\chromium\" >nul || exit /b 1
type tools\package\THIRD-PARTY-chromium.txt >> "%DIST%\THIRD-PARTY.txt" || exit /b 1
:nochromium
if exist LICENSE copy /y LICENSE "%DIST%\LICENSE.txt" >nul
rem libarchive, zlib and liblzma: linked into mw3launcher.exe, their licences from
rem tools\windows\build_deps_archive.cmd's prefix; FreeType's (static in mw3launcher.exe, RmlUi's text) from
rem build_deps_ttf.cmd's. The launcher loads no SDL3_ttf (only the Linux launcher does).
for /d %%d in (deps\archive\share\licenses\* deps\ttf\share\licenses\freetype-*) do (
  mkdir "%DIST%\licenses\%%~nxd" 2>nul
  copy /y "%%d\*" "%DIST%\licenses\%%~nxd\" >nul || exit /b 1
)
rem The other libraries' release folders (not a -VC.zip SDL3_ttf left in deps\: the package's is deps\ttf's).
for /d %%d in (deps\*) do echo %%~nxd| findstr /i /r /c:"^archive$" /c:"^ttf$" /c:"^SDL3_ttf-" >nul || (
  mkdir "%DIST%\licenses\%%~nxd" 2>nul
  for %%f in ("%%d\LICENSE*" "%%d\COPYING*" "%%d\README-SDL.txt") do copy /y "%%f" "%DIST%\licenses\%%~nxd\" >nul
)
for /d %%d in ("%DIST%\licenses\*") do dir /b /a-d "%%d" >nul 2>nul || echo Warning: no licence file found for %%~nxd: copy it into licenses\%%~nxd by hand.
mkdir "%DIST%\licenses\saira-condensed"
copy /y assets\launcher\font-OFL.txt "%DIST%\licenses\saira-condensed\OFL.txt" >nul || exit /b 1
mkdir "%DIST%\licenses\rmlui"
copy /y extern\re-kit\third_party\rmlui\LICENSE.txt "%DIST%\licenses\rmlui\" >nul || exit /b 1
copy /y extern\re-kit\third_party\rmlui\Include\RmlUi\Core\Containers\LICENSE.txt "%DIST%\licenses\rmlui\LICENSE-containers.txt" >nul || exit /b 1
mkdir "%DIST%\licenses\miniz"
copy /y extern\re-kit\third_party\miniz\LICENSE "%DIST%\licenses\miniz\" >nul || exit /b 1
mkdir "%DIST%\licenses\monocypher"
copy /y extern\re-kit\third_party\monocypher\LICENCE.md "%DIST%\licenses\monocypher\" >nul || exit /b 1

rem Every DLL the launcher loads is in the folder or part of Windows; no game file or game program is.
powershell -NoProfile -ExecutionPolicy Bypass -File tools\windows\check_dist.ps1 "%DIST%" %KNOWNARG% || exit /b 1
rem Every program in it carries the UTF-8 code page in its manifest (tools\package\code_page.py): without it, a user
rem or folder name outside the system's code page is read wrong.
python -I tools\package\code_page.py "%DIST%" || exit /b 1

tar -a -c -f "build-win\dist\%NAME%.zip" -C "build-win\dist\%NAME%" BattleTech || exit /b 1
rem The portable zip for people, <zip>-portable.zip (rekit/portable.h): the same folder with portable.txt, which keeps
rem the launcher's files, and the games it installs, in its folder. The usual zip above stays unmarked: launchers up
rem to 2.3.3 update a zip copy from any BattleTech-Launcher-* ending in -win64.zip and would take the mark, so this
rem name never ends so (docs/launcher.md, Portable). The mark goes again before the Setup is made from this folder.
copy /y tools\windows\dist\portable.txt "%DIST%\portable.txt" >nul || exit /b 1
tar -a -c -f "build-win\dist\%NAME%-portable.zip" -C "build-win\dist\%NAME%" BattleTech || exit /b 1
del "%DIST%\portable.txt" || exit /b 1

rem The installer, BattleTech-Launcher-Setup-<version>.exe (tools\windows\installer.iss),
rem with Inno Setup's compiler: iscc on the PATH (scoop's shim), else its usual folders.
set ISCC=
for %%i in (iscc.exe) do if not "%%~$PATH:i"=="" set "ISCC=%%~$PATH:i"
for %%d in ("%LOCALAPPDATA%\Programs\Inno Setup 7" "%LOCALAPPDATA%\Programs\Inno Setup 6" "%ProgramFiles(x86)%\Inno Setup 7" "%ProgramFiles(x86)%\Inno Setup 6" "%ProgramFiles%\Inno Setup 7") do (
  if not defined ISCC if exist "%%~d\ISCC.exe" set "ISCC=%%~d\ISCC.exe"
)
if not defined ISCC (
  echo Warning: Inno Setup's ISCC.exe not found, so no installer was made ^(docs/windows.md, Packaging^).
  goto :done
)
"%ISCC%" /Qp "/DAppVersion=%VER%" "/DDist=%CD%\%DIST%" "/DStem=%MW3_PKG_STEM%" "/O%CD%\build-win\dist" tools\windows\installer.iss || exit /b 1
if not defined CEF goto :done
rem The small packages: the same without Chromium's own files, as a Setup and a zip that no one opens by mistake.
set SMALL=build-win\dist\%NAME%-small
if exist "%SMALL%" rmdir /s /q "%SMALL%"
mkdir "%SMALL%" || exit /b 1
python -I extern\re-kit\tools\window\small_update.py make windows "%DIST%" "%SMALL%\BattleTech" build-win\dist\small-windows.json || exit /b 1
if exist "build-win\dist\%NAME%*.update" del "build-win\dist\%NAME%*.update"
tar -a -c -f "build-win\dist\%NAME%-small.zip" -C "%SMALL%" BattleTech || exit /b 1
ren "build-win\dist\%NAME%-small.zip" "%NAME%.update" || exit /b 1
"%ISCC%" /Qp "/DAppVersion=%VER%" "/DDist=%CD%\%SMALL%\BattleTech" /DSmall "/DStem=%MW3_PKG_STEM%" "/O%CD%\build-win\dist" tools\windows\installer.iss || exit /b 1
ren "build-win\dist\%NAME%-setup-small.exe" "%NAME%-setup.update" || exit /b 1
python -I extern\re-kit\tools\window\small_update.py check windows "build-win\dist\%NAME%.update" "build-win\dist\%NAME%.zip" build-win\dist\small-windows.json || exit /b 1
if defined CEF (echo Setup:   build-win\dist\%NAME%-setup.exe) else echo Setup:   build-win\dist\%MW3_PKG_STEM%-Setup-%VER%.exe

:done
echo Package: %DIST%
echo Zip:     build-win\dist\%NAME%.zip
echo Portable: build-win\dist\%NAME%-portable.zip
