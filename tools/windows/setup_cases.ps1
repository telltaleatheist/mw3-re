# Runs the launcher Setup's cases (docs/launcher.md, The launcher's Setup) on a Windows machine, headless, each
# checked by check_install.ps1 -Breaks. Every Setup here is built with stand-in AppIds, so no real registration is
# read or changed: the "old shared" registration is a stand-in GUID too, installed first by the case that needs it.
# Every Setup here is a twin (installer.iss /DTwin=Twin; the old ones' texts renamed the same way): its shortcuts
# ("BattleTech Twin") and its family record (battletech-root-Twin.txt) are names no player's install has, and it writes
# no real place of the player's, even for a moment (twin_safe.ps1, Twin-Iss -ByMode): each .iss copy's Start menus,
# desktops, %APPDATA% (the record, the taskbar pins it repoints) and its ProgramData swap folder are under <Work>\twin,
# where the cases' own pins and records go too. Every real place a twin could write (twin_safe's Watch-Lines: the Start
# menus, desktops, pins, the BattleTech folders, the Uninstall keys but the stand-ins) is compared before and after
# each case and over the whole run, before anything is cleared: a change fails the run. The install folders made by the
# cases are removed; the real MechWarrior 3 Rebuild folder and its registration are compared before and after.
# The twins' default folders are under -Work (installer.iss /DFamilyRootStandIn: <Work>\family\userpf\BattleTech and
# ...\commonpf\BattleTech, the same choice as the real ones), so a player's own launcher in the real Programs\BattleTech
# or Program Files\BattleTech is compared before and after, and never touched.
#
# Case 21 (the silent self-update) runs over ssh in an administrator shell: no window is waited on.
# Case 22 (BT-136, the update at exit) too, its launchers with SDL's dummy video and audio.
# Case 23 (BT-129) builds 2.5.3's Setup from the checkout's v2.5.3 commit (e7086289f).
# Case 24 (the normal-user check) runs the launcher of an all-users install under restricted.ps1's token (a standard
# user's, no account: Administrators deny-only, Medium integrity), on its own desktop, headless.
# Case 25 (BT-207, a Setup stopped part way) updates -Prev, the package folder of an earlier release (-PrevVersion), to
# -New, both real packages of different versions; it builds the last Setup before BT-207 from its commit (0708526db).
# Case 26 (BT-206) is a package with Chromium: another version's folder goes once the new launcher is in, and the
# uninstaller takes Chromium's cache; nothing else goes, and nothing behind a link. Its Chromium folders are made up.
# Case 27 (BT-282): a package with Chromium refuses a Windows older than it needs and changes nothing. Its stand-in is a
# Setup that needs a later Windows than there is (/DMinWindows).
# No launcher here sees the games installed on this computer (BT-207: a twin found the player's own MechCommander Gold
# and asked it for its state): each runs with --hidden, the one a Setup opens too, which reads no registry and no family
# folder, and every launcher's log is looked through at the end. Cases 18 to 20 need their window: refused where a game
# is installed.
#   setup_cases.ps1 -Work <empty scratch folder> -New <package folder: ...\BattleTech-Launcher-<v>-win64\BattleTech>
#                   -Version <v> [-Cases 1,2,...] [-Mw3Setup <MechWarrior 3 alone's Setup (mech3-re) built with
#                   /DStem=MW3-alone /DSharedAppId=<$TS below> /DAloneAppId=<-Mw3AppId>> -Mw3AppId <its stand-in>]
# MechWarrior 3 alone's Setup installs in place in the old alone folder it finds by the old shared key (-Mw3Dir,
# the stand-in 1.8.2 folder unless given).
# Run it from the checkout (tools\windows is found beside it), in an administrator shell (the all-users cases).
# Cases 18 to 20 open the launcher's window (its self-update through UPDATE, the portable copy's update while it
# runs, a kit game's output redirect): run them in the desktop session (a one-off scheduled task at the highest run
# level, -Cases 18,19,20 -KitStub <kit_stub.exe built from kit_stub.c>), never over ssh. They use file:// fixtures
# only (no network): the update lists, an unsigned SHA256SUMS a stand-in sources.json allows, no catalog, counts to
# a closed local port. MW3_UPDATE_SETUP_ARGS runs the downloaded Setup silent (a player's shows its pages).
param(
  [Parameter(Mandatory = $true)][string]$Work,
  [Parameter(Mandatory = $true)][string]$New,
  [Parameter(Mandatory = $true)][string]$Version,
  [int[]]$Cases = @(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17),
  [string]$Mw3Setup,
  [string]$Mw3AppId = 'B7E5F003-1A2B-4C3D-8E4F-5A6B7C8D9E03',
  [string]$Mw3Dir,
  [string]$Iscc = 'iscc',
  [string]$AloneIss,  # MechWarrior 3 alone 1.8.2's installer.iss, where the checkout has no v1.8.2 tag (mech3-re's)
  [string]$KitStub,   # case 20's stand-in kit game (kit_stub.exe)
  [string]$Prev,      # case 25's earlier package folder
  [string]$PrevVersion,
  [switch]$Quick      # case 25: only for me, whole and stopped after the first file, no break
)
$ErrorActionPreference = 'Stop'
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Repo = Resolve-Path (Join-Path $Here '..\..')
$Kit = Join-Path $Repo 'extern\re-kit\tools'
$TL = 'B7E5F001-1A2B-4C3D-8E4F-5A6B7C8D9E01'   # the launcher's AppId, stand-in
$TS = 'B7E5F002-1A2B-4C3D-8E4F-5A6B7C8D9E02'   # the old shared AppId, stand-in
$RealShared = '920C98A6-550D-41A3-839E-540B93B8F40D'
$RealLauncher = '5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3'
$Twin = 'Twin'                                 # installer.iss /DTwin: the twins' shortcut, record and update-folder names
$Uninstall = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall'
$Check = Join-Path $Here 'check_install.ps1'
. (Join-Path $Kit 'windows\twin_safe.ps1')

if (Test-Path $Work) { if (@(Get-ChildItem -Force $Work).Count) { throw "$Work is not empty" } }
New-Item -ItemType Directory -Force $Work | Out-Null
$TwinDir = Join-Path $Work 'twin'                # Twin-Iss -ByMode: the twins' Start menus, desktops, %APPDATA%, swap folder
$StandIns = @($TL, $TS, $Mw3AppId)
$WatchAll = Watch-Lines $StandIns @() @('BattleTech')               # the whole run's: before anything
# What every launcher started here has, the ones a Setup opens too, whatever a case sets: nothing sent to the site (a
# case 21 launcher opened with no MW3_REPORT_TO reported a start there), no folder of the player's (a check run won't
# start without a usual folder, BT-201; the games' are beside it); and %TEMP% is this run's.
$RunEnv = @{ MW3_REPORT_TO = 'http://127.0.0.1:9/report'; MW3_COUNTS_TO = 'http://127.0.0.1:9/hit'; REKIT_OWN_TRAFFIC = '1'; MW3_NO_IMPORT = '1'
             MW3_CATALOG_START = 'none'; MW3_USUAL_FOLDER = (Join-Path $Work 'env\usual\MechWarrior 3'); MW3_PREF_ROOT = (Join-Path $Work 'env\pref')
             MW3_GAMES_DIR = (Join-Path $Work 'env\games'); TEMP = (Join-Path $Work 'temp'); TMP = (Join-Path $Work 'temp') }
$RunEnvWas = @{}
foreach ($k in $RunEnv.Keys) {
  if ($k -ne 'TMP' -and $RunEnv[$k] -like "$Work*") { New-Item -ItemType Directory -Force $RunEnv[$k] | Out-Null }
  $RunEnvWas[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $RunEnv[$k], 'Process') }
$PF = Join-Path $Work 'pf'                       # stand-in parent of the old installs
$OldDefault = Join-Path $PF 'MechWarrior 3 Rebuild'  # the old default folder's name, never the real one
$Chosen = Join-Path $PF 'Chosen Folder'
if (-not $Mw3Dir) { $Mw3Dir = $OldDefault }
$FamilyRoot = Join-Path $Work 'family'          # installer.iss /DFamilyRootStandIn: the twins' default folders
$NewAll = Join-Path $FamilyRoot 'commonpf\BattleTech'
$NewMe = Join-Path $FamilyRoot 'userpf\BattleTech'
$RealAll = Join-Path $env:ProgramFiles 'BattleTech'  # a player's launcher may be in these: compared, never touched
$RealMe = Join-Path $env:LOCALAPPDATA 'Programs\BattleTech'
# Case 21 alone installs into its own folders under -Work (a player's launcher may be in the default ones: never
# touched then, never removed by Uninstall-All).
$OnlyOwnFolders = -not @($Cases | Where-Object { $_ -ne 21 }).Count
function Guard-Folders([string[]]$dirs) {
  foreach ($d in $dirs) { if (Test-Path $d) { throw "$d exists already: these cases install there; move it first" } }
}
if (-not $OnlyOwnFolders) { Guard-Folders @($NewAll, $NewMe) }
# Case 12's MechWarrior 3 Setup comes built: not a twin_safe twin (its Start menu, desktop and record would be the
# real ones), so it is not run until it is built here through Twin-Iss.
if ($Cases -contains 12 -and $Mw3Setup) { throw 'case 12: -Mw3Setup is built outside this script, so it is not a twin_safe twin: not run' }
if (@($Cases | Where-Object { $_ -ge 18 -and $_ -le 20 }).Count) {
  $games = @(foreach ($r in 'HKLM:\SOFTWARE', 'HKLM:\SOFTWARE\WOW6432Node', 'HKCU:\SOFTWARE') {
    Get-ChildItem "$r\Microsoft\Windows\CurrentVersion\Uninstall" -ErrorAction SilentlyContinue | ForEach-Object { "$($_.GetValue('DisplayName'))" } |
      Where-Object { $_ -match "MechWarrior|MechCommander|Pirate's Moon|Crescent Hawk" } })
  $games += @($RealAll, $RealMe | Where-Object { Test-Path $_ } | ForEach-Object { Get-ChildItem -LiteralPath $_ -Directory } | Where-Object { $_.Name -match 'Mech|Moon|Crescent' } | ForEach-Object { $_.FullName })
  if ($games.Count) { throw "cases 18 to 20 open a launcher with its window, which would find the games installed here: $($games -join ', ')" }
}
# The break: the define ignored (the twins' folders the real ones), the same guard stops on a real launcher there.
$realThere = @($RealAll, $RealMe | Where-Object { Test-Path $_ })
$GuardBreak = if ($realThere.Count) { try { Guard-Folders @($RealAll, $RealMe); 'NOT caught' } catch { 'caught' } } else { 'not shown (no real launcher folder here)' }
foreach ($g in $TL, $TS) {
  foreach ($k in "HKLM:\$Uninstall\{$g}_is1", "HKCU:\$Uninstall\{$g}_is1") { if (Test-Path $k) { throw "a stand-in registration is left from an earlier run: $k" } }
}

function Log([string]$s) { Write-Host $s; Add-Content -LiteralPath (Join-Path $Work 'cases.log') -Value $s }
Log "every program started here has: $((& cmd /c 'set' | Where-Object { $_ -match '^(MW3_|REKIT_|TEMP=|TMP=)' }) -join '; ')"

# --- The real install, compared at the end -------------------------------------------------------------
function Real-State() {
  $lines = @()
  foreach ($g in $RealShared, $RealLauncher) {
    foreach ($k in "HKLM:\$Uninstall\{$g}_is1", "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\{$g}_is1", "HKCU:\$Uninstall\{$g}_is1") {
      if (Test-Path $k) { $p = Get-ItemProperty $k; $lines += "$k = $($p.'Inno Setup: App Path') $($p.DisplayVersion)" }
    }
  }
  $reals = @(Join-Path $env:ProgramFiles 'MechWarrior 3 Rebuild')
  $reals += @($RealAll, $RealMe)  # a player's launcher there: compared, never touched
  foreach ($real in $reals) {
    if (Test-Path $real) {
      $lines += Get-ChildItem -LiteralPath $real -Recurse -File | ForEach-Object { "$($_.FullName) $($_.Length) $($_.LastWriteTimeUtc.Ticks)" }
    }
  }
  return $lines
}
$RealBefore = Real-State

# --- Shortcuts saved, and put back ---------------------------------------------------------------------
# The twin's (Twin-Iss -ByMode), never the real ones: what the cases make there is cleared between them.
$LinkDirs = @{
  'Programs' = (Join-Path $TwinDir 'user\programs'); 'CommonPrograms' = (Join-Path $TwinDir 'common\programs')
  'Desktop' = (Join-Path $TwinDir 'user\desktop'); 'CommonDesktop' = (Join-Path $TwinDir 'common\desktop')
  'Pins' = (Join-Path $TwinDir 'appdata\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar')
}
$RealLinkNames = @('BattleTech.lnk', 'MechWarrior 3.lnk', 'MechWarrior 3 Rebuild - Read me.lnk', 'BattleTech - Read me.lnk')
$TwinLinkNames = @("BattleTech $Twin.lnk", "MechWarrior 3 $Twin.lnk", "MechWarrior 3 Rebuild $Twin - Read me.lnk", "BattleTech $Twin - Read me.lnk")
$LinkNames = $RealLinkNames + $TwinLinkNames + @('BattleTech setup-cases pin.lnk')
# The twins' family record (the new Setup writes it): saved, and put back after each case. The real one: a tripwire.
$RootRecord = Join-Path $TwinDir "appdata\BattleTech\battletech-root-$Twin.txt"
$RealRootRecord = Join-Path $env:APPDATA 'BattleTech\battletech-root.txt'
$RealRootHash = if (Test-Path -LiteralPath $RealRootRecord) { (Get-FileHash -LiteralPath $RealRootRecord).Hash } else { 'none' }
$RootSaved = Join-Path $Work 'saved-root.txt'
$RootHad = Test-Path -LiteralPath $RootRecord
if ($RootHad) { New-Item -ItemType Directory -Force $Work | Out-Null; Copy-Item -LiteralPath $RootRecord $RootSaved; $RootHash = (Get-FileHash -LiteralPath $RootRecord).Hash }
function Restore-Root() {
  if ($RootHad) { Copy-Item -LiteralPath $RootSaved $RootRecord -Force }
  elseif (Test-Path -LiteralPath $RootRecord) { Remove-Item -LiteralPath $RootRecord -Force }
}
$Saved = Join-Path $Work 'saved-links'
$SavedList = @()
# A twin's shortcut in a real folder (from a run before twin_safe): named, never removed here.
foreach ($d in [Environment]::GetFolderPath('Programs'), [Environment]::GetFolderPath('CommonPrograms'),
               [Environment]::GetFolderPath('DesktopDirectory'), [Environment]::GetFolderPath('CommonDesktopDirectory')) {
  foreach ($n in $TwinLinkNames) { $f = Join-Path $d $n; if (Test-Path -LiteralPath $f) { Log "a twin's shortcut from an earlier run in a real folder (left as it is): $f" } }
}
foreach ($k in $LinkDirs.Keys) {
  foreach ($n in $LinkNames) {
    $f = Join-Path $LinkDirs[$k] $n
    if (Test-Path -LiteralPath $f) {
      New-Item -ItemType Directory -Force (Join-Path $Saved $k) | Out-Null
      Copy-Item -LiteralPath $f (Join-Path $Saved $k)
      $SavedList += [pscustomobject]@{ Dir = $k; Name = $n; Hash = (Get-FileHash -LiteralPath $f).Hash }
    }
  }
}
Log ("saved {0} shortcuts: {1}" -f $SavedList.Count, (($SavedList | ForEach-Object { "$($_.Dir)\$($_.Name)" }) -join ', '))
# After every case: a real-named shortcut made in the twin's folders (an old .iss's name Twin-Names missed) or the
# real record changed fails the run (the real folders themselves: the watch).
$Tripped = @()
function Check-Real() {
  foreach ($k in $LinkDirs.Keys) {
    foreach ($n in $RealLinkNames) {
      $f = Join-Path $LinkDirs[$k] $n
      $was = @($SavedList | Where-Object { $_.Dir -eq $k -and $_.Name -eq $n })
      $now = if (Test-Path -LiteralPath $f) { (Get-FileHash -LiteralPath $f).Hash } else { 'none' }
      if ($now -ne $(if ($was.Count) { $was[0].Hash } else { 'none' })) { $script:Tripped += "$k\$n" }
    }
  }
  $now = if (Test-Path -LiteralPath $RealRootRecord) { (Get-FileHash -LiteralPath $RealRootRecord).Hash } else { 'none' }
  if ($now -ne $RealRootHash) { $script:Tripped += 'battletech-root.txt' }
}
# A real-named shortcut that is as it was is never touched (a player's own, perhaps held by OneDrive): only one a
# case changed or removed is put back, and one a case made is removed. The twins' names and the pin: removed.
function Restore-Links() {
  foreach ($k in $LinkDirs.Keys) {
    foreach ($n in $LinkNames) {
      $f = Join-Path $LinkDirs[$k] $n
      $was = @($SavedList | Where-Object { $_.Dir -eq $k -and $_.Name -eq $n })
      $there = Test-Path -LiteralPath $f
      if ($was.Count) {
        if ($there -and (Get-FileHash -LiteralPath $f).Hash -eq $was[0].Hash) { continue }
        Copy-Item -LiteralPath (Join-Path (Join-Path $Saved $k) $n) $LinkDirs[$k] -Force
      } elseif ($there) { Remove-Item -LiteralPath $f -Force }
    }
  }
}

# --- The Setups ------------------------------------------------------------------------------------------
$Iss = Join-Path $Work 'iss'
New-Item -ItemType Directory -Force $Iss | Out-Null
Push-Location $Repo
& python -I (Join-Path $Kit 'package\installer.py') (Join-Path $Iss 'joined.iss')
$code = $LASTEXITCODE; Pop-Location
if ($code) { throw 'installer.py failed' }
Copy-Item (Join-Path $Iss 'joined.ico') (Join-Path $Iss 'mw3.ico')  # beside an earlier .iss, which names it so
[IO.File]::WriteAllText((Join-Path $Iss 'new.iss'), (Twin-Iss ([IO.File]::ReadAllText((Join-Path $Iss 'joined.iss'))) $TwinDir -ByMode -Families 'BattleTech'))
# The launcher's Setup before 2.3.0 and MechWarrior 3 alone 1.8.2's, their AppId the stand-in and their shortcuts the
# twins' names (their texts take no /DTwin).
function Twin-Names([string]$text) {
  return $text.Replace($RealShared, $TS).Replace('#define Shortcut "BattleTech"', "#define Shortcut `"BattleTech $Twin`"").
    Replace('#define Shortcut "MechWarrior 3"', "#define Shortcut `"MechWarrior 3 $Twin`"").Replace('MechWarrior 3.lnk', "MechWarrior 3 $Twin.lnk").
    Replace('MechWarrior 3 Rebuild - Read me', "MechWarrior 3 Rebuild $Twin - Read me")
}
# An earlier .iss's launcher opened again by its Setup: hidden, as this one's twin (installer.iss, ReopenHidden).
function Reopen-Hidden([string]$text) {
  $page = 'Filename: "{app}\mw3launcher.exe"; Description:'
  if (-not $text.Contains($page)) { throw 'Reopen-Hidden: no [Run] line that opens the launcher' }
  return $text.Replace($page, 'Filename: "{app}\mw3launcher.exe"; Parameters: "--hidden --nosound"; Description:').Replace('"--after-update"', '"--after-update --hidden --nosound"')
}
function From-Git([string]$ref, [string]$to) {
  $ErrorActionPreference = 'Continue'
  $text = & git -C $Repo show "${ref}:tools/windows/installer.iss"
  $ErrorActionPreference = 'Stop'
  if ($LASTEXITCODE) { throw "git show ${ref} failed" }
  (Twin-Iss (Twin-Names (Reopen-Hidden ($text -join "`r`n"))) $TwinDir -ByMode -Families 'BattleTech') | Set-Content -LiteralPath $to -Encoding UTF8
}
From-Git 'cf38b1c2a' (Join-Path $Iss 'old-launcher.iss')
if ($AloneIss) { (Twin-Iss (Twin-Names (Reopen-Hidden (Get-Content -Raw -LiteralPath $AloneIss))) $TwinDir -ByMode -Families 'BattleTech') | Set-Content -LiteralPath (Join-Path $Iss 'alone.iss') -Encoding UTF8 }
else { From-Git 'v1.8.2' (Join-Path $Iss 'alone.iss') }

# Package folders: the new one as built; the old launcher's (the same files: a real program for --version);
# 1.2.4's shape (the games beside it); MechWarrior 3 alone's (mw3.exe and its launcher, no mw3pm.exe).
function Dist([string]$name, [string[]]$extra) {
  $d = Join-Path $Work "dist-$name"
  Copy-Item -Recurse $New $d
  foreach ($e in $extra) { Copy-Item (Join-Path $New 'mw3launcher.exe') (Join-Path $d $e) }
  return $d
}
$DistOld = Dist 'old' @()
$Dist124 = Dist '124' @('mw3.exe', 'mw3pm.exe')
$DistAlone = Dist 'alone' @('mw3.exe')
function Build([string]$file, [string]$out, [string[]]$defs) {
  New-Item -ItemType Directory -Force $out | Out-Null
  $a = @('/Qp', "/O$out") + $defs + @((Join-Path $Iss $file))
  $ErrorActionPreference = 'Continue'  # iscc's stderr lines are not failures; its exit code says
  $said = & $Iscc @a 2>&1
  $ErrorActionPreference = 'Stop'
  if ($LASTEXITCODE) { Write-Host "iscc: $((Get-Command $Iscc).Source) $($a -join ' ')"; $said | ForEach-Object { Write-Host $_ }; throw "iscc $file failed ($LASTEXITCODE)" }
  return (Get-ChildItem -LiteralPath $out -Filter *.exe | Select-Object -First 1).FullName
}
$S = Join-Path $Work 'setups'
$SetupNew = Build 'new.iss' "$S\new" @("/DAppVersion=$Version", "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
$SetupFail = Build 'new.iss' "$S\fail" @("/DAppVersion=$Version", "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot", '/DFailForTest')
$SetupOld = Build 'old-launcher.iss' "$S\old" @('/DAppVersion=2.2.0-stand-in', "/DDist=$DistOld")
$Setup124 = Build 'old-launcher.iss' "$S\old124" @('/DAppVersion=1.2.4-stand-in', "/DDist=$Dist124")
$SetupAlone = Build 'alone.iss' "$S\alone" @('/DAppVersion=1.8.2-stand-in', "/DDist=$DistAlone", '/DStem=MW3-alone')
Log "built: $SetupNew, $SetupFail, $SetupOld, $Setup124, $SetupAlone"
if ($Cases -contains 21 -or $Cases -contains 22 -or $Cases -contains 24) {
  $SetupNext = Build 'new.iss' "$S\next" @('/DAppVersion=9.0.1', "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  Log "built: $SetupNext (case 21's update)"
}
if ($Cases -contains 22) {
  # Case 22's breaks (BT-136): a Setup that does not wait for a running launcher, and one that never opens it again.
  $SetupNoWait = Build 'new.iss' "$S\nowait" @('/DAppVersion=9.0.1', "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot", '/DNoLauncherWait')
  $SetupNoReopen = Build 'new.iss' "$S\noreopen" @('/DAppVersion=9.0.1', "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot", '/DNoReopen')
  Log "built: $SetupNoWait, $SetupNoReopen (case 22's breaks)"
}
if ($Cases -contains 23) {
  # 2.5.3's Setup, the twin of its own text, over a package that still ships assets\launcher\sources.json; and the
  # break: this Setup without its RemoveEarlierFiles line for that file.
  $ErrorActionPreference = 'Continue'
  $text253 = & git -C $Repo show 'e7086289f:tools/windows/installer.iss'
  $ErrorActionPreference = 'Stop'
  if ($LASTEXITCODE) { throw 'git show e7086289f failed' }
  [IO.File]::WriteAllText((Join-Path $Iss 'v253.iss'), (Twin-Iss (Reopen-Hidden ($text253 -join "`r`n")) $TwinDir -ByMode -Families 'BattleTech'))
  $Dist253 = Dist '253' @()
  [IO.File]::WriteAllText((Join-Path $Dist253 'assets\launcher\sources.json'), '{"stand-in": "2.5.3 shipped this file"}', (New-Object Text.UTF8Encoding $false))
  $Setup253 = Build 'v253.iss' "$S\v253" @('/DAppVersion=2.5.3', "/DDist=$Dist253", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  $newText = [IO.File]::ReadAllText((Join-Path $Iss 'new.iss'))
  $delLine = "DeleteFile(App + 'assets\launcher\sources.json');"
  if (-not $newText.Contains($delLine)) { throw "new.iss has no line: $delLine" }
  [IO.File]::WriteAllText((Join-Path $Iss 'nodelete.iss'), $newText.Replace($delLine, ''))
  $SetupNoDelete = Build 'nodelete.iss' "$S\nodelete" @("/DAppVersion=$Version", "/DDist=$New", "/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  Log "built: $Setup253, $SetupNoDelete (case 23)"
}
$Fault25 = @(); $Gone25 = @()
if ($Cases -contains 25) {
  # Setups that stop dead after the file named by /STOPAFTER (as a shutdown would end them), logging each file as it is in:
  # this one, and the last before BT-207 (its launcher in the middle, the files it removes first).
  function Stop-Iss([string]$text, [string]$to) {
    $n = 0
    $lines = foreach ($l in $text -split "`r?`n") {
      if ($l -match '^Source: .*; Flags: ignoreversion' ) { $n++; "$l; AfterInstall: FileDone" } else { $l }
    }
    if (-not $n) { throw 'Stop-Iss: no [Files] line' }
    $code = @"
function TheProcess: THandle; external 'GetCurrentProcess@kernel32.dll stdcall';
function EndProcess(H: THandle; Code: Cardinal): Boolean; external 'TerminateProcess@kernel32.dll stdcall';
procedure FileDone();
var
  Name: String;
begin
  Name := ExpandConstant(CurrentFilename);
  Name := Copy(Name, Length(ExpandConstant('{app}')) + 2, Length(Name));
  Log('file done: ' + Name);
  if CompareText(Name, ExpandConstant('{param:STOPAFTER|}')) = 0 then EndProcess(TheProcess(), 7);
end;

"@
    $joined = $lines -join "`r`n"
    $at = [regex]::Match($joined, '(?im)^procedure FailForTest\(\);')
    if (-not $at.Success) { throw 'Stop-Iss: no FailForTest to go before' }
    [IO.File]::WriteAllText($to, $joined.Insert($at.Index, ($code -replace "`r?`n", "`r`n")))
  }
  Stop-Iss ([IO.File]::ReadAllText((Join-Path $Iss 'new.iss'))) (Join-Path $Iss 'stop.iss')
  $ErrorActionPreference = 'Continue'
  $textBefore = & git -C $Repo show '0708526db:tools/windows/installer.iss'
  $ErrorActionPreference = 'Stop'
  if ($LASTEXITCODE) { throw 'git show 0708526db failed' }
  $textBefore = Twin-Iss (Reopen-Hidden ($textBefore -join "`r`n")) $TwinDir -ByMode -Families 'BattleTech'
  [IO.File]::WriteAllText((Join-Path $Iss 'before.iss'), $textBefore)
  Stop-Iss $textBefore (Join-Path $Iss 'stop-before.iss')
  $d25 = @("/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  $SetupPrev = Build 'before.iss' "$S\prev" (@("/DAppVersion=$PrevVersion", "/DDist=$Prev") + $d25)
  # -New with files no earlier version has, in the program's folder and below it: what a stopped Setup misses.
  $New25 = Dist '25' @()
  foreach ($f in 'assets\new\page.html', 'licenses\new\LICENSE', 'zz-new.dll') {
    New-Item -ItemType Directory -Force (Split-Path (Join-Path $New25 $f)) | Out-Null; [IO.File]::WriteAllText((Join-Path $New25 $f), "$Version $f") }
  $Setup25 = Build 'new.iss' "$S\whole25" (@("/DAppVersion=$Version", "/DDist=$New25") + $d25)
  $SetupStop = Build 'stop.iss' "$S\stop" (@("/DAppVersion=$Version", "/DDist=$New25") + $d25)
  $SetupStopBefore = Build 'stop-before.iss' "$S\stopbefore" (@("/DAppVersion=$Version", "/DDist=$New25") + $d25)
  $DistBig = Join-Path $Work 'dist-big'; Copy-Item -Recurse $New25 $DistBig
  $bytes = New-Object byte[] (300MB); (New-Object Random 25).NextBytes($bytes); [IO.File]::WriteAllBytes((Join-Path $DistBig 'assets\big.bin'), $bytes); $bytes = $null
  $SetupBig = Build 'new.iss' "$S\big" (@("/DAppVersion=$Version", "/DDist=$DistBig") + $d25)
  Log "built: $SetupPrev, $SetupStop, $SetupStopBefore, $SetupBig (case 25)"
}

if ($Cases -contains 26) {
  $d26 = @("/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  $Setup26 = @{}
  foreach ($v in '1.0.0', '2.0.0') {
    $d = Dist "26-$v" @()
    Get-ChildItem -LiteralPath $d -Directory -Filter 'chromium-*' | Remove-Item -Recurse -Force
    New-Item -ItemType Directory -Force (Join-Path $d "chromium-$v\locales") | Out-Null
    foreach ($f in 'launcher-window.exe', 'locales\en-US.pak') { [IO.File]::WriteAllText((Join-Path $d "chromium-$v\$f"), $v) }
    $Setup26[$v] = Build 'new.iss' "$S\26-$v" (@("/DAppVersion=v$v", "/DDist=$d") + $d26)
  }
  $Setup26['fail'] = Build 'new.iss' "$S\26-fail" (@('/DAppVersion=v2.0.0', "/DDist=$d", '/DFailForTest') + $d26)
  # The breaks: no old Chromium removed, no cache removed, and links gone through.
  $t26 = [IO.File]::ReadAllText((Join-Path $Iss 'new.iss'))
  $breaks26 = [ordered]@{ 'nochromium' = @("RemoveOurs(ExpandConstant('{app}'), False, '{#Chromium}');", ''); 'nocache' = @("`n  RemoveCaches();", '')
                          'noid' = @('; AppUserModelID: "{#Program}"', '')
                          'links' = @("FILE_ATTRIBUTE_REPARSE_POINT <> 0 then Kind := 'l'", "FILE_ATTRIBUTE_REPARSE_POINT < 0 then Kind := 'l'") }
  foreach ($b in $breaks26.Keys) {
    if (-not $t26.Contains($breaks26[$b][0])) { throw "new.iss has no line: $($breaks26[$b][0])" }
    [IO.File]::WriteAllText((Join-Path $Iss "26-$b.iss"), $t26.Replace($breaks26[$b][0], $breaks26[$b][1]))
    $Setup26[$b] = Build "26-$b.iss" "$S\26-$b" (@('/DAppVersion=v2.0.0', "/DDist=$d") + $d26)
  }
  Log "built: $($Setup26.Values -join ', ') (case 26)"
}
if ($Cases -contains 27) {
  $d27 = @("/DLauncherAppId=$TL", "/DSharedAppId=$TS", "/DTwin=$Twin", "/DFamilyRootStandIn=$FamilyRoot")
  $Setup27 = @{}
  foreach ($v in '1.0.0', '2.0.0', '3.0.0') {  # 3.0.0: a small one's, with 2.0.0's Chromium
    $d = Dist "27-$v" @()
    Get-ChildItem -LiteralPath $d -Directory -Filter 'chromium-*' | Remove-Item -Recurse -Force
    $c = Join-Path $d "chromium-$(if ($v -eq '3.0.0') { '2.0.0' } else { $v })"
    New-Item -ItemType Directory -Force $c | Out-Null
    [IO.File]::WriteAllText((Join-Path $c 'launcher-window.exe'), (Split-Path -Leaf $c)); [IO.File]::WriteAllText((Join-Path $d 'README.txt'), $v)
    [IO.File]::WriteAllText((Join-Path $c 'chromium-files.txt'), "$((Get-FileHash -LiteralPath (Join-Path $c 'launcher-window.exe')).Hash.ToLower())  $(Split-Path -Leaf $c)/launcher-window.exe`n")
    if ($v -eq '3.0.0') { Remove-Item -LiteralPath (Join-Path $c 'launcher-window.exe') }
    $a = @("/DAppVersion=v$v", "/DDist=$d") + $(if ($v -eq '3.0.0') { @('/DSmall') } else { @() }) + $d27
    $Setup27[$v] = Build 'new.iss' "$S\27-$v" $a
    if ($v -ne '1.0.0') { $Setup27["old $v"] = Build 'new.iss' "$S\27-old-$v" (@('/DMinWindows=10.0.65000') + $a) }
  }
  # The break: the same without its MinVersion.
  $t27 = [IO.File]::ReadAllText((Join-Path $Iss 'new.iss'))
  if (-not $t27.Contains('MinVersion={#MinWindows}')) { throw 'new.iss has no MinVersion' }
  [IO.File]::WriteAllText((Join-Path $Iss '27-break.iss'), $t27.Replace('MinVersion={#MinWindows}', ''))
  $Setup27['break'] = Build '27-break.iss' "$S\27-break" (@('/DAppVersion=v2.0.0', "/DDist=$(Join-Path $Work 'dist-27-2.0.0')", '/DMinWindows=10.0.65000') + $d27)
  Log "built: $($Setup27.Values -join ', ') (case 27)"
}

# --- Running and cleaning ----------------------------------------------------------------------------------
$n = 0
function Run-Setup([string]$exe, [string]$mode, [string]$dir) {
  $script:n++
  $log = Join-Path $Work ("setup-{0:D2}.log" -f $script:n)
  $line = "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /$mode /LOG=`"$log`""
  if (-not $mode) { $line = $line.Replace(' / ', ' ') }  # no mode given: the Setup's own default
  if ($dir) { $line += " /DIR=`"$dir`"" }
  $p = Start-Process -FilePath $exe -ArgumentList $line -Wait -PassThru
  Log "  ran $(Split-Path -Leaf (Split-Path -Parent $exe)) /$mode$(if ($dir) { " /DIR=$dir" }): exit $($p.ExitCode), log $log"
  return [pscustomobject]@{ Code = $p.ExitCode; Log = $log }
}
function Uninstall-All() {
  foreach ($g in @($TL, $TS) + $(if ($Mw3AppId) { @($Mw3AppId) } else { @() })) {
    foreach ($k in "HKLM:\$Uninstall\{$g}_is1", "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\{$g}_is1", "HKCU:\$Uninstall\{$g}_is1") {
      if (-not (Test-Path $k)) { continue }
      $u = ((Get-ItemProperty $k).UninstallString).Trim('"')
      if (Test-Path -LiteralPath $u) { Start-Process -FilePath $u -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait | Out-Null }
      for ($i = 0; $i -lt 120 -and (Test-Path $k); $i++) { Start-Sleep -Milliseconds 500 }
      if (Test-Path $k) { Remove-Item $k -Recurse -Force; Log "  (removed a stuck stand-in key $k)" }
    }
  }
  # Only the folders these cases make.
  $made = @($PF)
  if (-not $OnlyOwnFolders) { $made += @($NewAll, $NewMe) }
  if ($Mw3Dir) { $made += $Mw3Dir }
  # A program just stopped (or the uninstaller's own copy ending) can hold a folder a while: tried for 3 min.
  foreach ($d in $made) {
    # A program still running from a case's own folder (a reopened launcher): named in the log, stopped by its id.
    if ($d -and (Test-Path -LiteralPath $d)) {
      $under = $d.TrimEnd('\') + '\'
      foreach ($p in @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith($under, [StringComparison]::OrdinalIgnoreCase) })) {
        Log "  (stopped $($p.ExecutablePath), id $($p.ProcessId), parent $($p.ParentProcessId): $($p.CommandLine))"
        Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
      }
    }
    for ($i = 0; $d -and (Test-Path -LiteralPath $d); $i++) {
      try { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction Stop; if ($i) { Log "  ($d held $($i / 2) s, then removed)" } }
      catch {
        if ($i -ge 360) {
          $recent = (Get-Date).AddMinutes(-5)
          Get-CimInstance Win32_Process | Where-Object { $_.CreationDate -gt $recent } | ForEach-Object { Log "  (running: $($_.ProcessId) $($_.ExecutablePath))" }
          throw
        }
        Start-Sleep -Milliseconds 500
      }
    }
  }
  Check-Real
  Restore-Links
  Restore-Root
}
function Pin-Count([string]$exe) {
  if (-not (Test-Path -LiteralPath $LinkDirs['Pins'])) { return 0 }
  $sh = New-Object -ComObject WScript.Shell
  return @(Get-ChildItem -LiteralPath $LinkDirs['Pins'] -Filter *.lnk | Where-Object { $sh.CreateShortcut($_.FullName).TargetPath -ieq $exe }).Count
}
# A pin case's own rows: the pin there (to the earlier launcher) before the new Setup, pointed at `to` after it.
function Expect-Pin([string]$name, [int]$before, [string]$from, [string]$to) {
  Expect-All "$name (the pin, in the twin's folder)" ([ordered]@{
    'break: the pin pointed at the earlier launcher before' = ($before -eq 1)
    'none to the earlier launcher now' = ((Pin-Count $from) -eq 0)
    'pointed at the new program' = ((Pin-Count $to) -eq 1) }) ''
}
function Pin-To([string]$exe) {
  New-Item -ItemType Directory -Force $LinkDirs['Pins'] | Out-Null
  $l = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $LinkDirs['Pins'] 'BattleTech setup-cases pin.lnk'))
  $l.TargetPath = $exe; $l.Save()
}
$results = @()
Log "break (the define ignored: the guard on the real launcher folders $RealAll, $RealMe): $GuardBreak"
$results += [pscustomobject]@{ Case = 'break: the define ignored, the guard stops on the real folder'; Ok = ($GuardBreak -ne 'NOT caught') }
function Expect([string]$name, [string[]]$checkArgs) {
  $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $Check, '-LauncherAppId', $TL, '-SharedAppId', $TS,
         '-Shortcut', "BattleTech $Twin", '-OldShortcut', "MechWarrior 3 $Twin", '-RootRecord', $RootRecord) + $checkArgs
  $ErrorActionPreference = 'Continue'; $out = & powershell @($a + @('-Breaks', '-TwinDir', $TwinDir)) 2>&1; $ErrorActionPreference = 'Stop'
  $code = $LASTEXITCODE
  $out | ForEach-Object { Log "    $_" }
  $script:results += [pscustomobject]@{ Case = $name; Ok = ($code -eq 0) }
  Log ("  {0}: {1}" -f $name, $(if ($code -eq 0) { 'PASS' } else { 'FAIL' }))
  # The break: the same checks in the real folders find none of the shortcuts (they were made in the twin's only).
  if ($checkArgs -contains '-Desktop') {
    $ErrorActionPreference = 'Continue'; $real = & powershell @a 2>&1; $ErrorActionPreference = 'Stop'
    $missing = @($real | Where-Object { "$_" -match '^FAIL  (Start-menu|desktop) shortcut to it' }).Count
    $ok = ($LASTEXITCODE -ne 0) -and ($missing -eq 2)
    $script:results += [pscustomobject]@{ Case = "$name break: none of it in the real folders"; Ok = $ok }
    Log ("  {0} break: none of it in the real folders ({1} of 2 shortcut checks fail there): {2}" -f $name, $missing, $(if ($ok) { 'PASS' } else { 'FAIL' }))
  }
}

# --- The window cases' pieces (18 to 20) -------------------------------------------------------------------
$Utf8 = New-Object Text.UTF8Encoding $false
function File-Url([string]$path) { return 'file:///' + ($path -replace '\\', '/') }
# A release list (one release, `tag`) of the files in <w>\pkg, their SHA256SUMS unsigned, and a sources.json whose
# unsigned_sums allows that of <w>'s lists only; its keys the built-in ones, its catalog nowhere.
function Update-Fixture([string]$w, [string]$tag, [string[]]$names) {
  $pkg = Join-Path $w 'pkg'
  $sums = ($names | ForEach-Object { '{0}  {1}' -f (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $pkg $_)).Hash.ToLower(), $_ }) -join "`n"
  [IO.File]::WriteAllText((Join-Path $pkg 'SHA256SUMS'), "$sums`n", $Utf8)
  $assets = @($names | ForEach-Object { [ordered]@{ name = $_; size = (Get-Item -LiteralPath (Join-Path $pkg $_)).Length; browser_download_url = (File-Url (Join-Path $pkg $_)) } })
  $assets += [ordered]@{ name = 'SHA256SUMS'; browser_download_url = (File-Url (Join-Path $pkg 'SHA256SUMS')) }
  $list = @([ordered]@{ tag_name = $tag; draft = $false; prerelease = $false; body = 'x'; assets = $assets })
  [IO.File]::WriteAllText((Join-Path $w 'update.json'), (ConvertTo-Json -InputObject $list -Depth 6), $Utf8)
  $keys = (Get-Content -Raw -LiteralPath (Join-Path $Repo 'assets\launcher\family.json') | ConvertFrom-Json).sources.keys  # built in since BT-129
  $src = [ordered]@{ sources = 1; catalog = @('file:///nowhere/catalog.json'); keys = @($keys); unsigned_sums = @((File-Url $w) + '/') }
  [IO.File]::WriteAllText((Join-Path $w 'sources.json'), (ConvertTo-Json -InputObject $src -Depth 4), $Utf8)
  return [pscustomobject]@{ Api = (File-Url (Join-Path $w 'update.json')); Sources = (Join-Path $w 'sources.json') }
}
# The launcher started hidden, or with its window (-Window: cases 18 to 20), --write-dir wd,
# the games' lists empty fixtures, no catalog fetched, counts to
# a closed port, plus `envs`; stopped by its id after `secs`. Its log: <wd>\mw3launcher.log.
function Run-Launcher([string]$exe, [string]$w, [string]$wd, [hashtable]$envs, [int]$secs, [switch]$Window) {
  New-Item -ItemType Directory -Force $wd, (Join-Path $w 'api'), (Join-Path $w 'games') | Out-Null
  foreach ($repo in 'mech3-re', 'mech3-pm-re', 'mech1-remake-re', 'mech1-re', 'inception-re', 'inception-remake-re', 'revenge-re') {
    [IO.File]::WriteAllText((Join-Path $w "api\$repo.json"), '[]', $Utf8)
  }
  # APPDATA its own: the family settings and record a twin launcher writes never reach the player's. REKIT_OWN_TRAFFIC:
  # its fetch of the live catalog marked as ours (BT-143, docs/launcher.md, Counts).
  $all = @{ MW3_GAMES_API = (File-Url (Join-Path $w 'api')) + '/{repo}.json'; MW3_GAMES_DIR = (Join-Path $w 'games'); MW3_CATALOG_START = 'none'
            MW3_NO_IMPORT = '1'; MW3_COUNTS_TO = 'http://127.0.0.1:9/hit'; APPDATA = (Join-Path $w 'appdata'); REKIT_OWN_TRAFFIC = '1' }
  if (-not $Window) { $all['LOCALAPPDATA'] = (Join-Path $w 'local') }
  foreach ($k in $envs.Keys) { $all[$k] = $envs[$k] }
  New-Item -ItemType Directory -Force $all['APPDATA'] | Out-Null
  $before = @{}
  foreach ($k in $all.Keys) { $before[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $all[$k], 'Process') }
  $timedOut = $false
  try {
    $p = Start-Process -FilePath $exe -ArgumentList "--write-dir `"$wd`" $(if ($Window) { '--window 640x480' } else { '--hidden' }) --nosound" -PassThru
    $null = $p.Handle  # the exit code kept
    if (-not $p.WaitForExit($secs * 1000)) { Stop-Process -Id $p.Id -Force; $timedOut = $true }
  } finally { foreach ($k in $all.Keys) { [Environment]::SetEnvironmentVariable($k, $before[$k], 'Process') } }
  $log = Join-Path $wd 'mw3launcher.log'
  $text = if (Test-Path -LiteralPath $log) { Get-Content -Raw -Encoding UTF8 -LiteralPath $log } else { '' }
  Log "  ran $exe$(if ($timedOut) { ': timed out, stopped' } else { ": exit $($p.ExitCode)" }), log $log"
  return [pscustomobject]@{ Code = $p.ExitCode; TimedOut = $timedOut; Log = $text }
}
# Windows Defender's detections since `t` (BT-136: its model took the launcher for a dropper once); -1 when they
# cannot be read, which fails the row.
function Defender-Since([datetime]$t) {
  try { return @(Get-MpThreatDetection -ErrorAction Stop | Where-Object { $_.InitialDetectionTime -gt $t }).Count } catch { return -1 }
}
# Case 25: a folder's files and sums, the Setup's own (unins*) and the zip's mark left out; and what of `want` is not in `have`.
function Tree-Of([string]$dir) {
  $root = (Get-Item -LiteralPath $dir).FullName.TrimEnd('\'); $files = @{}
  foreach ($f in Get-ChildItem -LiteralPath $root -Recurse -Force -File) {
    $rel = $f.FullName.Substring($root.Length + 1)
    if ($rel -notmatch '^(unins\d+\..*|portable\.txt)$') { $files[$rel] = (Get-FileHash -LiteralPath $f.FullName).Hash }
  }
  return $files
}
function Tree-Diff([hashtable]$want, [hashtable]$have) { return @($want.Keys | Where-Object { $have[$_] -ne $want[$_] }) }
# Case 22 (BT-136): the at-exit Setup started by `r` is waited for, a start made while it runs, then its end and the
# launcher it opens (MW3_USUAL_FOLDER: the same write folder) waited for.
function Start-During-Setup([string]$w, [string]$wd, [string]$exe, [string]$staged, [hashtable]$envs, [string]$key) {
  $t = Get-Date
  # The starts after the first inherit its variables and are 9.0.0 too: nothing newer for them.
  [IO.File]::WriteAllText((Join-Path $w 'update.json'), '[]', $Utf8)
  $since = $t.AddMinutes(-3)
  $setupUp = Wait-For { @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -ieq $staged }).Count } 20
  $r2 = Run-Launcher $exe $w $wd $envs 60
  $setupGone = Wait-For { -not @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -ieq $staged }).Count } 300
  $log = Join-Path $wd 'mw3launcher.log'
  $reopened = Wait-For { (Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -SimpleMatch 'opened again by its Setup' -Quiet) } 30
  $newGone = Wait-For { -not @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -ieq $exe }).Count } 90
  $all = if (Test-Path -LiteralPath $log) { Get-Content -Raw -Encoding UTF8 -LiteralPath $log } else { '' }
  $leftover = Stop-Started $exe
  $copies = @(Get-ChildItem -LiteralPath $env:TEMP -Directory -Filter 'MW3-Rebuild-*finishing-*' -ErrorAction SilentlyContinue | Where-Object { $_.CreationTime -ge $t }).Count
  $slog = Get-ChildItem -LiteralPath $env:TEMP -Filter 'Setup Log *.txt' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $since } |
          Where-Object { (Get-Content -Raw -LiteralPath $_.FullName).Contains('/AFTEREXIT') } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
  $stext = if ($slog) { Get-Content -Raw -LiteralPath $slog.FullName } else { '' }
  $ver = if (Test-Path $key) { (Get-ItemProperty $key).DisplayVersion } else { '' }
  Log "    the start during the Setup: exit $($r2.Code); the Setup ended $setupGone; reopened $reopened; copies in %TEMP% $copies; left running and stopped $leftover; Setup log $(if ($slog) { $slog.FullName } else { 'none' })"
  return [pscustomobject]@{ SetupUp = $setupUp; R2 = $r2; Second = $r2.Log; SetupGone = $setupGone; Reopened = $reopened; NewGone = $newGone
                            All = $all; Leftover = $leftover; Copies = $copies; SetupLog = $stext; Version = $ver }
}
# Case 21's processes, by id only: a program started from `path` (the relaunched launcher, a Setup waiting on its pages)
# and the Setup's own .tmp child (Inno's setup.tmp in %TEMP%\is-*.tmp).
function Stop-Started([string]$path) {
  $ps = @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -and $_.ExecutablePath -ieq $path })
  foreach ($p in $ps) {
    Get-CimInstance Win32_Process -Filter "ParentProcessId = $($p.ProcessId)" | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
  }
  return $ps.Count
}
# The newest Setup log in %TEMP% made after `since` (SetupLogging=yes: "Setup Log <date> #NNN.txt").
function Setup-Log-Since([datetime]$since) {
  return Get-ChildItem -LiteralPath $env:TEMP -Filter 'Setup Log *.txt' -ErrorAction SilentlyContinue |
         Where-Object { $_.LastWriteTime -ge $since } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
}
function Wait-For([scriptblock]$done, [int]$secs) {
  for ($i = 0; $i -lt $secs * 2; $i++) { if (& $done) { return $true }; Start-Sleep -Milliseconds 500 }
  return $false
}
# A case's own checks: each a name and a value that must be true. Their breaks are the same checks judged where they
# must fail (case 19: before the update; case 20: the other run), each listed as a check of its own.
function Expect-All([string]$name, [System.Collections.Specialized.OrderedDictionary]$checks, [string]$logText) {
  $bad = @($checks.Keys | Where-Object { -not $checks[$_] })
  foreach ($k in $checks.Keys) { Log ("    {0}: {1}" -f $k, $(if ($checks[$k]) { 'yes' } else { 'NO' })) }
  if ($bad.Count -and $logText) {
    $logText -split "`n" | Where-Object { $_ -match 'update|Setup|portable|started|stopped|focus|\| ' } | Select-Object -First 40 | ForEach-Object { Log "      $_" }
  }
  $ok = ($bad.Count -eq 0)
  $script:results += [pscustomobject]@{ Case = $name; Ok = $ok }
  Log ("  {0}: {1}" -f $name, $(if ($ok) { 'PASS' } else { 'FAIL' }))
}

# A case's watch row: no real place changed from its start to its end, judged before anything is cleared.
function Watch-Case([string]$name, [string[]]$before) {
  $d = @(Watch-Diff $before (Watch-Lines $StandIns @() @('BattleTech')))
  $d | ForEach-Object { Log "    REAL PLACE CHANGED: $_" }
  $script:results += [pscustomobject]@{ Case = "$name no real place changed"; Ok = ($d.Count -eq 0) }
  Log ("  {0} no real place changed: {1}" -f $name, $(if ($d.Count) { "FAIL ($($d.Count) lines)" } else { 'PASS' }))
}
try {
  foreach ($c in $Cases) {
    Uninstall-All
    $caseWatch = Watch-Lines $StandIns @() @('BattleTech')
    switch ($c) {
      1 { Log 'case 1: all users, nothing before'
          $commonAsReal = Join-Path $TwinDir 'common\programs'  # the break below: the twin's all-users Start menu watched as if real
          $wb = Watch-Lines $StandIns @($commonAsReal) @('BattleTech')
          $r = Run-Setup $SetupNew 'ALLUSERS' ''
          $caught = @(Watch-Diff $wb (Watch-Lines $StandIns @($commonAsReal) @('BattleTech')) | Where-Object { $_ -like "now F $commonAsReal\BattleTech $Twin.lnk *" })
          Expect-All '1 break: the watch catches an all-users Start-menu write' ([ordered]@{
            'the shortcut made in the watched folder is a changed line' = ($caught.Count -eq 1) }) ''
          Expect '1 all users' @('-Hive', 'HKLM', '-Dir', $NewAll, '-Version', $Version, '-Desktop', '-OldGone', '-Recorded', '-SetupLog', $r.Log, '-LogText', 'started by this account (')
          # The over-the-shoulder check's own: elevated by the account that started it, its shared folder gone at once
          # (another account starting it needs a second account: not run here).
          $slog = [IO.File]::ReadAllText($r.Log)
          # The twin's swap folder is under <Work>\twin\commonappdata (Twin-Iss -ByMode); the real ProgramData looked at too.
          $swapAt = Join-Path $TwinDir 'commonappdata'
          $swap = @($swapAt, $env:ProgramData | ForEach-Object { Get-ChildItem -LiteralPath $_ -Filter 'BattleTech-setup-*' -Directory -ErrorAction SilentlyContinue })
          Expect-All '1 over the shoulder: none' ([ordered]@{
            'the starting account is this one' = $slog.Contains('started by this account (')
            'not taken for another account' = -not $slog.Contains('started by another account')
            'no shared folder left (the twin''s or ProgramData)' = ($swap.Count -eq 0)
            # The Setup reads the starter's account through the swap folder: its line above says that worked there.
            'break: the twin''s swap folder is under <Work>\twin' = ([IO.File]::ReadAllText((Join-Path $Iss 'new.iss'))).Contains("$swapAt\{#Pas(FamilyName)}-setup-")
          }) $slog }
      2 { Log 'case 2: just me, nothing before'
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '2 just me' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-Recorded') }
      3 { Log 'case 3: just me, then all users (one launcher left)'
          Run-Setup $SetupNew 'CURRENTUSER' '' | Out-Null
          $r = Run-Setup $SetupNew 'ALLUSERS' ''
          Expect '3 mode switch up' @('-Hive', 'HKLM', '-Dir', $NewAll, '-Version', $Version, '-Desktop', '-SetupLog', $r.Log, '-LogText', 'also installed in the other mode') }
      4 { Log 'case 4: all users, then just me (the all-users copy kept, logged, no permission asked)'
          Run-Setup $SetupNew 'ALLUSERS' '' | Out-Null
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '4 mode switch down' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OtherKept', '-SetupLog', $r.Log, '-LogText', ': kept, an install only for me leaves it')
          $t = Get-Content -Raw -LiteralPath $r.Log
          $c4 = [ordered]@{}
          $c4['the all-users copy''s files still there'] = (Test-Path -LiteralPath (Join-Path $NewAll 'mw3launcher.exe'))
          $asked = { param($s) $s.Contains('asking Windows for rights') -or $s.Contains('running the BattleTech launcher (HKLM') }
          $c4['no permission asked, its uninstaller not run'] = -not (& $asked $t)
          $c4['break: the line a run that asked logs is caught'] = (& $asked 'asking Windows for rights to run the BattleTech launcher (HKLM64)''s uninstaller (all users)')
          Expect-All '4 nothing removed, nothing asked' $c4 $t }
      5 { Log 'case 5: the launcher before 2.3.0, all users, its default folder: moved'
          Run-Setup $SetupOld 'ALLUSERS' $OldDefault | Out-Null
          Pin-To (Join-Path $OldDefault 'mw3launcher.exe')
          $pin = Pin-Count (Join-Path $OldDefault 'mw3launcher.exe')
          $r = Run-Setup $SetupNew 'ALLUSERS' ''
          Expect '5 old launcher moved (all users)' @('-Hive', 'HKLM', '-Dir', $NewAll, '-Version', $Version, '-Desktop', '-OldGone', '-OldDirGone', $OldDefault)
          Expect-Pin '5' $pin (Join-Path $OldDefault 'mw3launcher.exe') (Join-Path $NewAll 'mw3launcher.exe') }
      6 { Log 'case 6: the launcher before 2.3.0, just me, its default folder: moved'
          Run-Setup $SetupOld 'CURRENTUSER' $OldDefault | Out-Null
          Pin-To (Join-Path $OldDefault 'mw3launcher.exe')
          $pin = Pin-Count (Join-Path $OldDefault 'mw3launcher.exe')
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '6 old launcher moved (just me)' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-OldDirGone', $OldDefault)
          Expect-Pin '6' $pin (Join-Path $OldDefault 'mw3launcher.exe') (Join-Path $NewMe 'mw3launcher.exe') }
      7 { Log 'case 7: the launcher before 2.3.0 in a folder the player chose: updated in place'
          Run-Setup $SetupOld 'CURRENTUSER' $Chosen | Out-Null
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '7 old launcher in place' @('-Hive', 'HKCU', '-Dir', $Chosen, '-Version', $Version, '-Desktop', '-OldGone', '-SetupLog', $r.Log, '-LogText', 'registration removed (the same folder)') }
      8 { Log 'case 8: 1.2.4 (the games beside the launcher), just me: moved, the games not carried'
          Run-Setup $Setup124 'CURRENTUSER' $OldDefault | Out-Null
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '8 1.2.4 moved' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-OldDirGone', $OldDefault) }
      9 { Log 'case 9: MechWarrior 3 alone 1.8.2, just me: handed back to it'
          Run-Setup $SetupAlone 'CURRENTUSER' $OldDefault | Out-Null
          Pin-To (Join-Path $OldDefault 'mw3launcher.exe')
          $pin = Pin-Count (Join-Path $OldDefault 'mw3launcher.exe')
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '9 alone handed back' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-AloneKept', $OldDefault, '-SetupLog', $r.Log, '-LogText', 'alone''s own launcher removed')
          Expect-Pin '9' $pin (Join-Path $OldDefault 'mw3launcher.exe') (Join-Path $OldDefault 'mw3.exe') }
      10 { Log 'case 10: MechWarrior 3 alone 1.8.2, all users, then the launcher just me: no rights, left and logged'
          Run-Setup $SetupAlone 'ALLUSERS' $OldDefault | Out-Null
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '10 alone, no rights' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-SetupLog', $r.Log, '-LogText', 'its launcher left (no administrator rights here)') }
      11 { Log 'case 11: a Setup that fails after its files: the old launcher kept'
          Run-Setup $SetupOld 'ALLUSERS' $OldDefault | Out-Null
          $r = Run-Setup $SetupFail 'ALLUSERS' ''
          Expect '11 failure rolled back' @('-Hive', 'None', '-Failed', '-OldDir', $OldDefault, '-Version', $Version, '-SetupLog', $r.Log, '-LogText', 'FailForTest') }
      12 { if (-not $Mw3Setup) { Log 'case 12: skipped (no -Mw3Setup)'; continue }
          Log 'case 12: the chain, silent: MechWarrior 3 alone 1.8.2, the launcher, then MechWarrior 3''s new Setup'
          Run-Setup $SetupAlone 'CURRENTUSER' $OldDefault | Out-Null
          Run-Setup $SetupNew 'CURRENTUSER' '' | Out-Null
          $r = Run-Setup $Mw3Setup 'CURRENTUSER' ''
          Expect '12 chain' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-Mw3AppId', $Mw3AppId, '-Mw3Dir', $Mw3Dir) }
      13 { Log 'case 13: the portable zip unpacked (its top folder BattleTech)'
          $pkg = Split-Path -Parent $New  # ...\<name>-<v>-win64, its zip beside it
          $zip = Get-Item -LiteralPath "$pkg.zip"
          $into = Join-Path $PF 'portable'
          New-Item -ItemType Directory -Force $into | Out-Null
          $ErrorActionPreference = 'Continue'; & tar -x -f $zip.FullName -C $into 2>&1 | Out-Null; $ErrorActionPreference = 'Stop'
          Expect '13 portable layout' @('-Hive', 'None', '-Dir', (Join-Path $into 'BattleTech'), '-Version', $Version, '-Portable') }
      16 { Log 'case 16: 2.2.0''s path: the launcher before 2.3.0 for all users, then the new Setup with no mode asked (only for me): the old one removed through the UAC prompt'
          Run-Setup $SetupOld 'ALLUSERS' $OldDefault | Out-Null
          Pin-To (Join-Path $OldDefault 'mw3launcher.exe')
          $pin = Pin-Count (Join-Path $OldDefault 'mw3launcher.exe')
          $r = Run-Setup $SetupNew '' ''
          Expect '16 2.2.0 all users to the family folder' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-OldDirGone', $OldDefault, '-SetupLog', $r.Log, '-LogText', 'asking Windows for rights')
          Expect-Pin '16' $pin (Join-Path $OldDefault 'mw3launcher.exe') (Join-Path $NewMe 'mw3launcher.exe') }
      17 { Log 'case 17: the family folder recorded (a non-ASCII path, UTF-8): the Setup goes there by default, and records it again'
          $fam = Join-Path $PF ("F{0}mily {1}n{2}code BattleTech" -f [char]0xE4, [char]0xDC, [char]0xEF)  # PowerShell 5.1 reads this file as ANSI
          New-Item -ItemType Directory -Force (Split-Path -Parent $RootRecord) | Out-Null
          [IO.File]::WriteAllText($RootRecord, "root=$fam`nscope=user`nby=mw3`nat=2026-11-28`n", (New-Object Text.UTF8Encoding $false))
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '17 recorded family folder' @('-Hive', 'HKCU', '-Dir', $fam, '-Version', $Version, '-Desktop', '-Recorded', '-SetupLog', $r.Log, '-LogText', 'the recorded family folder') }
      18 { Log 'case 18 (window): the launcher before 2.3.0 updates itself through UPDATE: the new Setup downloaded, checked against SHA256SUMS, started (silent here) as the launcher quits; the old one moved to the family folder'
          Run-Setup $SetupOld 'CURRENTUSER' $OldDefault | Out-Null
          $w = Join-Path $Work 'w18'
          New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
          $names = @('BattleTech-Launcher-Setup-9.0.0.exe', 'MW3-Rebuild-Setup-9.0.0.exe')  # the new name, and 2.2.0's copy
          foreach ($nm in $names) { Copy-Item $SetupNew (Join-Path $w "pkg\$nm") }
          $fx = Update-Fixture $w 'v9.0.0' $names
          $slog = Join-Path $Work 'setup-w18.log'
          $r = Run-Launcher -Window (Join-Path $OldDefault 'mw3launcher.exe') $w (Join-Path $w 'wd') @{
            MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_UPDATE_GO = '1'; MW3_LAUNCHER_NAV = 'next,prev,prev,press'
            MW3_UPDATE_SETUP_ARGS = "/VERYSILENT`n/SUPPRESSMSGBOXES`n/NORESTART`n/LOG=$slog" } 120
          $setupDone = Wait-For { (Test-Path -LiteralPath $slog) -and (Select-String -LiteralPath $slog -SimpleMatch 'Log closed.' -Quiet) } 240
          Log "    the Setup's log: $slog (ended: $setupDone)"
          Expect-All '18 self-update through UPDATE (the launcher''s side)' ([ordered]@{
            'quit by itself' = (-not $r.TimedOut) -and $r.Code -eq 0
            'CHECK FOR UPDATES pressed' = $r.Log.Contains('focus CHECK FOR UPDATES')
            'the newer launcher found' = $r.Log.Contains('UPDATE AVAILABLE 9.0.0')
            'the Setup started with its 4 arguments' = $r.Log.Contains('the Setup started with 4 arguments')
            'the new Setup said running' = $r.Log.Contains('The new Setup is running')
            'the Setup ran to its end' = $setupDone }) $r.Log
          Expect '18 self-update through UPDATE (the install)' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-OldDirGone', $OldDefault) }
      19 { Log 'case 19 (window): the portable copy updates itself through UPDATE while it runs: the zip''s files renamed in, the running ones set aside and listed, a game''s folder beside it untouched; the next start removes the listed ones only'
          $zip = "$(Split-Path -Parent $New).zip"
          $into = Join-Path $PF 'portable'
          $w = Join-Path $Work 'w19'
          New-Item -ItemType Directory -Force $into, (Join-Path $w 'pkg'), (Join-Path $w 'src') | Out-Null
          $ErrorActionPreference = 'Continue'
          & tar -x -f $zip -C $into 2>&1 | Out-Null
          & tar -x -f $zip -C (Join-Path $w 'src') 2>&1 | Out-Null
          $ErrorActionPreference = 'Stop'
          $copy = Join-Path $into 'BattleTech'
          $game = Join-Path $copy 'MechWarrior 3'
          New-Item -ItemType Directory -Force (Join-Path $game 'install') | Out-Null
          [IO.File]::WriteAllText((Join-Path $game 'rebuild-game-folder.txt'), 'mw3', $Utf8)
          [IO.File]::WriteAllText((Join-Path $game 'install\SDL3.dll.update-old'), 'the game''s', $Utf8)
          # The release's zip: this package's files and one more, so the update is seen.
          [IO.File]::WriteAllText((Join-Path $w 'src\BattleTech\update-marker.txt'), 'from 9.0.0', $Utf8)
          $name = 'BattleTech-Launcher-9.0.0-win64.zip'
          $ErrorActionPreference = 'Continue'; & tar -a -c -f (Join-Path $w "pkg\$name") -C (Join-Path $w 'src') BattleTech 2>&1 | Out-Null; $ErrorActionPreference = 'Stop'
          # A release has its Setup too (a release counts only with the platform's file, platform_asset): a stand-in,
          # not a program, so a copy that took it instead of the zip fails the checks below.
          $setup = 'BattleTech-Launcher-Setup-9.0.0.exe'
          [IO.File]::WriteAllText((Join-Path $w "pkg\$setup"), 'not a program', $Utf8)
          $fx = Update-Fixture $w 'v9.0.0' @($name, $setup)
          $exe = Join-Path $copy 'mw3launcher.exe'
          $list = Join-Path $copy '.launcher-update-old.txt'
          # The breaks: before the update, the checks of its result fail.
          $before = [ordered]@{
            'break: no new file before' = -not (Test-Path -LiteralPath (Join-Path $copy 'update-marker.txt'))
            'break: no aside before' = -not (Test-Path -LiteralPath "$exe.update-old")
            'break: no list before' = -not (Test-Path -LiteralPath $list) }
          $r = Run-Launcher -Window $exe $w (Join-Path $w 'wd') @{
            MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_UPDATE_GO = '1'; MW3_LAUNCHER_NAV = 'next,prev,prev,press'
            MW3_UPDATE_NO_RESTART = '1'; MW3_LAUNCHER_FRAMES = '900' } 120
          $listed = if (Test-Path -LiteralPath $list) { Get-Content -LiteralPath $list } else { @() }
          $gameKept = { ((Get-Content -Raw -LiteralPath (Join-Path $game 'rebuild-game-folder.txt')) -eq 'mw3') -and ((Get-Content -Raw -LiteralPath (Join-Path $game 'install\SDL3.dll.update-old')) -eq 'the game''s') }
          Expect-All '19 portable update while running' ([ordered]@{
            'ended (its frames)' = -not $r.TimedOut
            'replaced in place' = $r.Log.Contains('a portable copy at') -and $r.Log.Contains('files put in place')
            'the new file there' = (Test-Path -LiteralPath (Join-Path $copy 'update-marker.txt'))
            'the running exe set aside and listed' = ($listed -contains 'mw3launcher.exe.update-old') -and (Test-Path -LiteralPath "$exe.update-old")
            'only asides listed' = (@($listed | Where-Object { $_ -notlike '*.update-old*' }).Count -eq 0)
            'the game folder kept' = (& $gameKept)
            'no staging left' = -not (Test-Path -LiteralPath (Join-Path $copy '.launcher-update'))
            'break: the new file was not there before' = $before['break: no new file before']
            'break: the aside was not there before' = $before['break: no aside before']
            'break: the list was not there before' = $before['break: no list before'] }) $r.Log
          # The next start (no update asked, another write dir): the listed asides go, nothing else.
          $r2 = Run-Launcher -Window $exe $w (Join-Path $w 'wd2') @{ MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_FRAMES = '120' } 90
          $leftAsides = @(Get-ChildItem -LiteralPath $copy -Recurse -File -Filter '*.update-old*' | Where-Object { $_.FullName -notlike "$game\*" })
          Expect-All '19 the next start' ([ordered]@{
            'started and ended' = -not $r2.TimedOut
            'said removed' = $r2.Log.Contains('files the last update replaced, removed')
            'the asides gone' = ($leftAsides.Count -eq 0)
            'the list gone' = -not (Test-Path -LiteralPath $list)
            'the game folder kept' = (& $gameKept)
            'the new file still there' = (Test-Path -LiteralPath (Join-Path $copy 'update-marker.txt')) }) $r2.Log }
      20 { if (-not $KitStub) { Log 'case 20: skipped (no -KitStub)'; continue }
          Log 'case 20 (window): a kit game''s output to <key>-output.log in the write dir; failing at its start, its last line on the status line, its game files offered'
          $w = Join-Path $Work 'w20'
          foreach ($fails in 1, 0) {
            $wd = Join-Path $w "wd$fails"
            New-Item -ItemType Directory -Force (Join-Path $wd 'music') | Out-Null
            [IO.File]::WriteAllText((Join-Path $wd 'music\track02.wav'), 'x', $Utf8)
            $r = Run-Launcher -Window (Join-Path $New 'mw3launcher.exe') $w $wd @{
              MW3_CHI_BIN = $KitStub; MW3_LAUNCHER_FRAMES = '400'; MW3_LAUNCHER_PRESS = 'INCEPTION ORIGINAL'; KIT_STUB_FAILS = "$fails"
              MW3_UPDATE_API = (File-Url (Join-Path $w 'none.json')) } 90
            $out = Join-Path $wd 'chi-output.log'
            $chk = [ordered]@{
              'ended' = -not $r.TimedOut
              'started, its output to ours' = $r.Log.Contains('Inception Rebuild started, its output to ') -and (Test-Path -LiteralPath $out)
              'its lines in the file' = (Test-Path -LiteralPath $out) -and ((Get-Content -Raw -LiteralPath $out) -match 'chi 0\.2\.0 starting')
              'its last lines in our log' = $r.Log.Contains('  | chi 0.2.0 starting') -and $r.Log.Contains('  | chi: loading the game files') }
            if ($fails) {
              $chk['its stderr too'] = $r.Log.Contains('  | chi: cannot open INCEPT.DAT: no such file')
              $chk['the status line says why'] = $r.Log.Contains('Inception Rebuild stopped at its start: chi: cannot open INCEPT.DAT: no such file')
              $chk['its game files offered'] = $r.Log.Contains('its game files offered')
            } else {
              $chk['closes well'] = $r.Log.Contains('  | chi: goodbye')
              $chk['break: no stderr line'] = -not $r.Log.Contains('cannot open INCEPT.DAT')
              $chk['break: no reason on the status line'] = -not $r.Log.Contains('stopped at its start')
              $chk['break: no game files offered'] = -not $r.Log.Contains('its game files offered')
            }
            Expect-All ("20 kit output ({0})" -f $(if ($fails) { 'fails' } else { 'closes well' })) $chk $r.Log
          } }
      21 { Log 'case 21: the launcher updates itself with no Setup pages (2026-11-29): /SILENT in its own scope and folder, opened again by the new Setup, for me and for all users; break: a copy not registered gets the pages'
          foreach ($mode in 'CURRENTUSER', 'ALLUSERS') {
            Uninstall-All
            $dir = Join-Path $PF "launcher-$mode"  # never the default folders (a player's launcher may be there)
            $hive = if ($mode -eq 'CURRENTUSER') { 'HKCU' } else { 'HKLM' }
            Run-Setup $SetupNew $mode $dir | Out-Null
            $w = Join-Path $Work "w21-$mode"
            New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
            $names = @('BattleTech-Launcher-Setup-9.0.1.exe')
            Copy-Item $SetupNext (Join-Path $w "pkg\$($names[0])")
            $fx = Update-Fixture $w 'v9.0.1' $names
            $exe = Join-Path $dir 'mw3launcher.exe'
            $wd2 = Join-Path $w 'wd2'  # the relaunched launcher's (MW3_USUAL_FOLDER: no --write-dir on its command line)
            $since = Get-Date
            $r = Run-Launcher $exe $w (Join-Path $w 'wd') @{
              MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_UPDATE_GO = '1'; MW3_LAUNCHER_NAV = 'next,prev,prev,press'
              MW3_LAUNCHER_APP_ID = $TL; MW3_USUAL_FOLDER = $wd2 } 120
            # The reopened launcher inherits these variables, and a twin's 9.0.1 is this same program (its own version older
            # than 9.0.1): the list emptied once the first one has quit, or it would update again and again.
            [IO.File]::WriteAllText((Join-Path $w 'update.json'), '[]', $Utf8)
            $relog = Join-Path $wd2 'mw3launcher.log'
            $reopened = Wait-For { (Test-Path -LiteralPath $relog) -and (Select-String -LiteralPath $relog -SimpleMatch 'opened again by its Setup' -Quiet) } 240
            $stopped = Stop-Started $exe
            $slog = Setup-Log-Since $since
            # The Setup closes its log just after starting the launcher again: waited for.
            $null = Wait-For { $slog -and (Select-String -LiteralPath $slog.FullName -SimpleMatch 'Log closed.' -Quiet) } 60
            $stext = if ($slog) { Get-Content -Raw -LiteralPath $slog.FullName } else { '' }
            # How long the Setup's own process outlives its log (2026-11-29: minutes, holding this folder): measured, then
            # stopped by its id if it is still there after 4 min.
            $dl = Join-Path $env:TEMP 'MW3-Rebuild-update\BattleTech-Launcher-Setup-9.0.1.exe'
            $t0 = Get-Date
            $gone = Wait-For { -not @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -ieq $dl }).Count } 240
            Log ("    the Setup's process after its log closed: {0} ({1:N0} s)" -f $(if ($gone) { 'ended' } else { "still there, stopped: $(Stop-Started $dl)" }), ((Get-Date) - $t0).TotalSeconds)
            $key = "${hive}:\$Uninstall\{$TL}_is1"
            $ver = if (Test-Path $key) { (Get-ItemProperty $key).DisplayVersion } else { '' }
            Log "    the Setup's log: $(if ($slog) { $slog.FullName } else { 'none' }); relaunched copies stopped: $stopped"
            Expect-All "21 silent self-update ($mode)" ([ordered]@{
              'quit by itself' = (-not $r.TimedOut) -and $r.Code -eq 0
              'the newer launcher found' = $r.Log.Contains('UPDATE AVAILABLE 9.0.1')
              'no pages, its own scope and folder' = $r.Log.Contains("the Setup runs without its pages (/$mode, into $dir)")
              'said installing' = $r.Log.Contains('The update is installing')
              'the Setup silent, asked to relaunch' = $stext.Contains('/SILENT') -and $stext.Contains('/RELAUNCH') -and $stext.Contains("/$mode")
              'the Setup ran to its end' = $stext.Contains('Log closed.')
              'installed 9.0.1 there' = ($ver -eq '9.0.1')
              'opened again, the version logged' = $reopened
              'no second update from the reopened one' = $reopened -and -not (Select-String -LiteralPath $relog -SimpleMatch 'The update is installing' -Quiet)
              'break: never the pages run' = -not $r.Log.Contains('The new Setup is running')
              'Defender: no detection since the case began' = ((Defender-Since $since) -eq 0) }) $r.Log
          }
          # The break: this copy's registration not found (another AppId): the Setup gets its pages, as before; it is
          # stopped while it waits on them, and nothing is installed.
          Uninstall-All
          $dir = Join-Path $PF 'launcher-break'
          Run-Setup $SetupNew 'CURRENTUSER' $dir | Out-Null
          $w = Join-Path $Work 'w21-break'
          New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
          $pkgSetup = Join-Path $w 'pkg\BattleTech-Launcher-Setup-9.0.1.exe'
          Copy-Item $SetupNext $pkgSetup
          $fx = Update-Fixture $w 'v9.0.1' @('BattleTech-Launcher-Setup-9.0.1.exe')
          $r = Run-Launcher (Join-Path $dir 'mw3launcher.exe') $w (Join-Path $w 'wd') @{
            MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_UPDATE_GO = '1'; MW3_LAUNCHER_NAV = 'next,prev,prev,press'
            MW3_LAUNCHER_APP_ID = $TS; MW3_USUAL_FOLDER = (Join-Path $w 'wd2') } 120
          Start-Sleep -Seconds 10
          $stopped = 0
          foreach ($f in Get-ChildItem -LiteralPath $env:TEMP -Filter 'MW3-Rebuild-update*' -Directory -ErrorAction SilentlyContinue) {
            foreach ($e in Get-ChildItem -LiteralPath $f.FullName -Filter '*.exe' -Recurse -ErrorAction SilentlyContinue) { $stopped += Stop-Started $e.FullName }
          }
          $ver = (Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1").DisplayVersion
          Log "    the waiting Setup stopped: $stopped"
          Expect-All '21 break: a copy not registered' ([ordered]@{
            'said not registered' = $r.Log.Contains('is not a Setup''s registered install')
            'the pages shown (the old way)' = $r.Log.Contains('The new Setup is running')
            'the Setup was waiting on its pages' = ($stopped -gt 0)
            'nothing installed' = ($ver -eq $Version)
            'break: no silent line' = -not $r.Log.Contains('without its pages') }) $r.Log 
          # The variant: a 2.3.0 launcher starts its update's Setup with no arguments, from %TEMP%\MW3-Rebuild-update. The
          # new Setup there (a twin's: MW3-Rebuild-update-Twin), its AppId installed, shows no pages and opens the launcher
          # again; the same Setup run from anywhere else waits on its pages.
          foreach ($where in 'update folder', 'elsewhere') {
            Uninstall-All
            $dir = Join-Path $PF 'launcher-230'
            Run-Setup $SetupNew 'CURRENTUSER' $dir | Out-Null
            $w = Join-Path $Work "w21-$($where.Replace(' ', '-'))"
            $from = if ($where -eq 'update folder') { Join-Path $env:TEMP "MW3-Rebuild-update-$Twin" } else { Join-Path $w 'Downloads' }
            New-Item -ItemType Directory -Force $from, (Join-Path $w 'appdata') | Out-Null
            $setup = Join-Path $from 'BattleTech-Launcher-Setup-9.0.1.exe'
            Copy-Item $SetupNext $setup -Force
            $slog = Join-Path $w 'setup.log'
            $wd2 = Join-Path $w 'wd2'
            [IO.File]::WriteAllText((Join-Path $w 'none.json'), '[]', $Utf8)  # the reopened launcher's lists: empty, no network
            $envs = @{ MW3_USUAL_FOLDER = $wd2; APPDATA = (Join-Path $w 'appdata'); MW3_CATALOG_START = 'none'; MW3_NO_IMPORT = '1'; MW3_COUNTS_TO = 'http://127.0.0.1:9/hit'
                       MW3_GAMES_API = (File-Url (Join-Path $w 'none.json')); MW3_GAMES_DIR = (Join-Path $w 'games'); MW3_UPDATE_API = (File-Url (Join-Path $w 'none.json')) }
            $before = @{}
            foreach ($k in $envs.Keys) { $before[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $envs[$k], 'Process') }
            try { $p = Start-Process -FilePath $setup -ArgumentList "/LOG=`"$slog`"" -PassThru; $null = $p.Handle }
            finally { foreach ($k in $envs.Keys) { [Environment]::SetEnvironmentVariable($k, $before[$k], 'Process') } }
            $ended = $p.WaitForExit($(if ($where -eq 'update folder') { 180 } else { 30 }) * 1000)  # elsewhere: still on its pages
            $relog = Join-Path $wd2 'mw3launcher.log'
            $reopened = $ended -and (Wait-For { Test-Path -LiteralPath $relog } 60)
            $stopped = (Stop-Started $setup) + (Stop-Started (Join-Path $dir 'mw3launcher.exe'))
            if ($ended) { $null = Wait-For { (Test-Path -LiteralPath $slog) -and (Select-String -LiteralPath $slog -SimpleMatch 'Log closed.' -Quiet) } 60 }
            $stext = if (Test-Path -LiteralPath $slog) { Get-Content -Raw -LiteralPath $slog } else { '' }
            $ver = (Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1").DisplayVersion
            Log "    from $from`: ended by itself $ended; stopped $stopped; installed $ver; the Setup's log $slog"
            if ($where -eq 'update folder') {
              Expect-All '21 variant: a 2.3.0 launcher''s update (no arguments)' ([ordered]@{
                'the Setup knew it (its log)' = $stext.Contains('started by a launcher''s update')
                'no pages: it ended by itself' = $ended -and $stext.Contains('Log closed.')
                'installed 9.0.1 there' = ($ver -eq '9.0.1')
                'the launcher opened again' = $reopened }) $stext
            } else {
              Expect-All '21 variant break: the same Setup from elsewhere' ([ordered]@{
                'not taken for an update' = -not $stext.Contains('started by a launcher''s update')
                'waiting on its pages' = (-not $ended) -and ($stopped -gt 0)
                'nothing installed' = ($ver -eq $Version) }) $stext
            }
            Remove-Item -LiteralPath $from -Recurse -Force -ErrorAction SilentlyContinue
          } }
      14 { Log 'case 14: no mode asked: only for me, the default'
          $r = Run-Setup $SetupNew '' ''
          Expect '14 default is just me' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone') }
      15 { Log 'case 15: the uninstaller leaves the games'' subfolders (and so the folder)'
          Run-Setup $SetupNew 'CURRENTUSER' '' | Out-Null
          $game = Join-Path $NewMe 'MechWarrior 3'
          New-Item -ItemType Directory -Force (Join-Path $game 'install') | Out-Null
          Copy-Item (Join-Path $NewMe 'mw3launcher.exe') (Join-Path $game 'mw3.exe')
          'a game file' | Set-Content (Join-Path $game 'install\MECH3.ZBD')
          $u = ((Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1").UninstallString).Trim('"')
          Start-Process -FilePath $u -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait | Out-Null
          for ($i = 0; $i -lt 120 -and (Test-Path "HKCU:\$Uninstall\{$TL}_is1"); $i++) { Start-Sleep -Milliseconds 500 }
          $ok = (-not (Test-Path "HKCU:\$Uninstall\{$TL}_is1")) -and -not (Test-Path (Join-Path $NewMe 'mw3launcher.exe')) -and
                (Test-Path (Join-Path $game 'mw3.exe')) -and (Test-Path (Join-Path $game 'install\MECH3.ZBD'))
          # The break: the same test on the launcher's own file, which the uninstaller did remove.
          $broken = Test-Path (Join-Path $NewMe 'mw3launcher.exe')
          Log "    launcher removed, game subfolder kept: $ok; break (the launcher's exe still there) caught: $(-not $broken)"
          $script:results += [pscustomobject]@{ Case = '15 uninstall keeps games'; Ok = ($ok -and -not $broken) }
          Log ("  15 uninstall keeps games: {0}" -f $(if ($ok -and -not $broken) { 'PASS' } else { 'FAIL' })) }
      22 { Log 'case 22: the launcher updates itself at its exit (BT-136): staged in the background, its Setup started silent as it closes, only for me, and waiting for it to end; a start while that Setup runs leaves a note and quits, and the Setup opens the new launcher at its end (no copy in %TEMP%); an all-users install is left alone'
          $since22 = Get-Date
          foreach ($mode in 'CURRENTUSER', 'ALLUSERS') {
            Uninstall-All
            $dir = Join-Path $PF "launcher22-$mode"
            $hive = if ($mode -eq 'CURRENTUSER') { 'HKCU' } else { 'HKLM' }
            Run-Setup $SetupNew $mode $dir | Out-Null
            $w = Join-Path $Work "w22-$mode"
            New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
            $name = 'BattleTech-Launcher-Setup-9.0.1.exe'
            Copy-Item $SetupNext (Join-Path $w "pkg\$name")
            $fx = Update-Fixture $w 'v9.0.1' @($name)
            $exe = Join-Path $dir 'mw3launcher.exe'
            $wd = Join-Path $w 'wd'
            $staged = Join-Path $wd "staged-setup\$name"
            $note = Join-Path $wd 'launcher-staged.txt'
            $envs = @{ MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_APP_ID = $TL; MW3_STAGE_AS_VERSION = '9.0.0'; MW3_UPDATE_STAGE = '1'; MW3_USUAL_FOLDER = $wd  # the launcher the Setup opens: no --write-dir
                       MW3_LAUNCHER_FRAMES = '300'; MW3_LAUNCHER_FRAMES_HOLD = 'checks,background'; SDL_VIDEO_DRIVER = 'dummy'; SDL_AUDIO_DRIVER = 'dummy' }
            $key = "${hive}:\$Uninstall\{$TL}_is1"
            $r = Run-Launcher $exe $w $wd $envs 120
            if ($mode -eq 'ALLUSERS') {
              Start-Sleep -Seconds 5
              Expect-All '22 an all-users install left alone' ([ordered]@{
                'quit by itself' = (-not $r.TimedOut) -and $r.Code -eq 0
                'the newer launcher found' = $r.Log.Contains('UPDATE AVAILABLE 9.0.1')
                'not staged, said why' = $r.Log.Contains('not staged: an all-users install')
                'nothing kept' = -not (Test-Path -LiteralPath $note) -and -not (Test-Path -LiteralPath $staged)
                'no Setup started' = -not $r.Log.Contains('Setup started silently at exit')
                'still its version' = ((Get-ItemProperty $key).DisplayVersion -eq $Version)
                'Defender: no detection since the case began' = ((Defender-Since $since22) -eq 0) }) $r.Log
              continue
            }
            $got = Start-During-Setup $w $wd $exe $staged $envs $key
            Expect-All '22 put in place at exit (CURRENTUSER)' ([ordered]@{
              'quit by itself' = (-not $r.TimedOut) -and $r.Code -eq 0
              'staged in the background' = $r.Log.Contains('v9.0.1 staged (setup): put in place at the next exit')
              'its Setup started at exit' = $r.Log.Contains("v9.0.1's Setup started silently at exit")
              'the Setup running at the next start' = $got.SetupUp
              'that start left the note and quit at once' = $got.Second.Contains('it opens the launcher when it ends') -and (-not $got.R2.TimedOut) -and $got.R2.Code -eq 0
              'no copy in %TEMP%' = ($got.Copies -eq 0)
              'the Setup waited for the launcher to end, and took the note' = $got.SetupLog.Contains('/AFTEREXIT') -and $got.SetupLog.Contains('a start of the launcher came while this Setup ran')
              'the Setup ended' = $got.SetupGone
              'installed 9.0.1' = ($got.Version -eq '9.0.1')
              'the new launcher opened by the Setup' = $got.Reopened
              'the new launcher ran and closed' = $got.NewGone -and $got.Leftover -eq 0
              'the stage, the note and the Setup cleared' = -not (Test-Path -LiteralPath $note) -and -not (Test-Path -LiteralPath $staged) -and -not (Test-Path -LiteralPath (Join-Path $wd 'launcher-reopen.txt'))
              'break: never started beside the Setup' = -not $got.Second.Contains('update check at the start')
              'Defender: no detection since the case began' = ((Defender-Since $since22) -eq 0) }) $got.All
          }
          # Break 1: a Setup that never takes the note (/DNoReopen) leaves no launcher open after a start during it.
          Uninstall-All
          $dir = Join-Path $PF 'launcher22-noreopen'
          Run-Setup $SetupNew 'CURRENTUSER' $dir | Out-Null
          $w = Join-Path $Work 'w22-noreopen'
          New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
          $name = 'BattleTech-Launcher-Setup-9.0.1.exe'
          Copy-Item $SetupNoReopen (Join-Path $w "pkg\$name")
          $fx = Update-Fixture $w 'v9.0.1' @($name)
          $exe = Join-Path $dir 'mw3launcher.exe'
          $wd = Join-Path $w 'wd'
          $staged = Join-Path $wd "staged-setup\$name"
          $envs = @{ MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_APP_ID = $TL; MW3_STAGE_AS_VERSION = '9.0.0'; MW3_UPDATE_STAGE = '1'; MW3_USUAL_FOLDER = $wd
                     MW3_LAUNCHER_FRAMES = '300'; MW3_LAUNCHER_FRAMES_HOLD = 'checks,background'; SDL_VIDEO_DRIVER = 'dummy'; SDL_AUDIO_DRIVER = 'dummy' }
          $r = Run-Launcher $exe $w $wd $envs 120
          $got = Start-During-Setup $w $wd $exe $staged $envs "HKCU:\$Uninstall\{$TL}_is1"
          Expect-All '22 break: a Setup that ignores the note opens nothing' ([ordered]@{
            'its Setup started at exit' = $r.Log.Contains("v9.0.1's Setup started silently at exit")
            'the start during it left the note' = $got.Second.Contains('it opens the launcher when it ends')
            'installed 9.0.1' = ($got.Version -eq '9.0.1')
            'no launcher opened' = -not $got.Reopened }) $got.All
          # Break 2: a running launcher and a Setup started as at exit. This Setup waits for it to end and installs; one
          # built without the wait (/DNoLauncherWait) meets it in Restart Manager and, with no box to answer, rolls back.
          foreach ($which in 'wait', 'nowait') {
            Uninstall-All
            $dir = Join-Path $PF "launcher22-$which"
            Run-Setup $SetupNew 'CURRENTUSER' $dir | Out-Null
            $w = Join-Path $Work "w22-$which"
            New-Item -ItemType Directory -Force (Join-Path $w 'api'), (Join-Path $w 'games'), (Join-Path $w 'appdata'), (Join-Path $w 'wd') | Out-Null
            [IO.File]::WriteAllText((Join-Path $w 'none.json'), '[]', $Utf8)
            $envs = @{ MW3_LAUNCHER_APP_ID = $TL; MW3_LAUNCHER_FRAMES = '900'; SDL_VIDEO_DRIVER = 'dummy'; SDL_AUDIO_DRIVER = 'dummy'; MW3_CATALOG_START = 'none'
                       MW3_NO_IMPORT = '1'; MW3_COUNTS_TO = 'http://127.0.0.1:9/hit'; APPDATA = (Join-Path $w 'appdata'); REKIT_OWN_TRAFFIC = '1'
                       MW3_GAMES_API = (File-Url (Join-Path $w 'none.json')); MW3_GAMES_DIR = (Join-Path $w 'games'); MW3_UPDATE_API = (File-Url (Join-Path $w 'none.json')) }
            $exe = Join-Path $dir 'mw3launcher.exe'
            $saved = @{}
            foreach ($k in $envs.Keys) { $saved[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $envs[$k], 'Process') }
            try { $lp = Start-Process -FilePath $exe -ArgumentList "--write-dir `"$(Join-Path $w 'wd')`" --hidden --nosound" -PassThru }
            finally { foreach ($k in $envs.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k], 'Process') } }
            Start-Sleep -Seconds 3
            $runningThen = -not $lp.HasExited
            $setup = if ($which -eq 'wait') { $SetupNext } else { $SetupNoWait }
            $slog = Join-Path $w 'setup.log'
            $sp = Start-Process -FilePath $setup -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR=`"$dir`" /AFTEREXIT /LOG=`"$slog`"" -PassThru
            $ended = $sp.WaitForExit(120000)
            $left = (Stop-Started $exe) + (Stop-Started $setup)
            $stext = if (Test-Path -LiteralPath $slog) { Get-Content -Raw -LiteralPath $slog } else { '' }
            $ver = (Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1" -ErrorAction SilentlyContinue).DisplayVersion
            Log "    $which`: the launcher running when the Setup started $runningThen; the Setup ended $ended; installed $ver; stopped $left"
            if ($which -eq 'wait') {
              Expect-All '22 the Setup waits for a running launcher' ([ordered]@{
                'the launcher was running' = $runningThen
                'the Setup waited for it' = $stext.Contains('the launcher has ended (waited')
                'installed 9.0.1' = ($ver -eq '9.0.1') }) $stext
            } else {
              Expect-All '22 break: a Setup without the wait rolls back' ([ordered]@{
                'the launcher was running' = $runningThen
                'Restart Manager could not close it' = $stext.Contains('Some applications could not be shut down')
                'rolled back, still its version' = ($ver -eq $Version) }) $stext
            }
          }
        }
      23 { Log 'case 23: 2.5.3 (its sources.json in assets\launcher), just me, then the new Setup: the file deleted (BT-129)'
          $src = Join-Path $NewMe 'assets\launcher\sources.json'
          Run-Setup $Setup253 'CURRENTUSER' '' | Out-Null
          $had = Test-Path -LiteralPath $src
          $was253 = (Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1").DisplayVersion -eq '2.5.3'
          $r = Run-Setup $SetupNew 'CURRENTUSER' ''
          Expect '23 the new Setup over 2.5.3' @('-Hive', 'HKCU', '-Dir', $NewMe, '-Version', $Version, '-Desktop', '-OldGone', '-Recorded')
          $gone = -not (Test-Path -LiteralPath $src)
          Uninstall-All
          Run-Setup $Setup253 'CURRENTUSER' '' | Out-Null
          Run-Setup $SetupNoDelete 'CURRENTUSER' '' | Out-Null
          Expect-All '23 sources.json deleted' ([ordered]@{
            '2.5.3 installed with its sources.json' = $had -and $was253
            'gone after the new Setup' = $gone
            'the launcher still there' = (Test-Path -LiteralPath (Join-Path $NewMe 'mw3launcher.exe'))
            'break: a Setup without the line keeps it' = (Test-Path -LiteralPath $src) }) '' }
      24 { Log 'case 24: all users, then the launcher as a standard user (restricted token): it runs from its own folders, cannot write {app}, finds the update and leaves the all-users install alone'
          . (Join-Path $Kit 'windows\restricted.ps1')
          $UserSid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
          $w = Join-Path $Work 'w24'
          New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
          & icacls $w /grant "*${UserSid}:(OI)(CI)M" | Out-Null  # the scratch the standard user writes (made elevated)
          Run-Setup $SetupNew 'ALLUSERS' '' | Out-Null
          # The stand-in {app} sits under -Work, whose drive may let Authenticated Users modify: Program Files' rules
          # instead (Administrators and SYSTEM full, Users read and run), so the probe below meets what a player's has.
          & icacls $NewAll /inheritance:r /grant:r '*S-1-5-32-544:(OI)(CI)F' '*S-1-5-18:(OI)(CI)F' '*S-1-5-32-545:(OI)(CI)RX' | Out-Null
          $exe = Join-Path $NewAll 'mw3launcher.exe'
          $listing = { (Get-ChildItem -LiteralPath $NewAll -Recurse -File -Force | Sort-Object FullName | ForEach-Object { "$($_.FullName) $((Get-FileHash -LiteralPath $_.FullName).Hash)" }) -join "`n" }
          $appBefore = & $listing
          $null = Start-Restricted "$env:windir\System32\whoami.exe" @('/groups', '/fo', 'csv') $w 'whoami' 60
          $adm = @($RestrictedOut -split "`r?`n" | Where-Object { $_.Contains('S-1-5-32-544') })
          $tokenOk = ($adm.Count -eq 1 -and $adm[0] -match 'deny only') -and $RestrictedOut.Contains('S-1-16-8192') -and -not $RestrictedOut.Contains('S-1-16-12288')
          $probe = Join-Path $NewAll 'standard-user-probe.txt'
          $null = Start-Restricted "$env:windir\System32\cmd.exe" @() $w 'probe-app' 60 ('/c ' + "echo x> `"$probe`"")
          $noWrite = -not (Test-Path -LiteralPath $probe)
          if (-not $noWrite) { Remove-Item -LiteralPath $probe -Force }
          $name = 'BattleTech-Launcher-Setup-9.0.1.exe'
          Copy-Item $SetupNext (Join-Path $w "pkg\$name")
          $fx = Update-Fixture $w 'v9.0.1' @($name)
          $wd = Join-Path $w 'wd'
          New-Item -ItemType Directory -Force $wd, (Join-Path $w 'api'), (Join-Path $w 'games'), (Join-Path $w 'appdata') | Out-Null
          foreach ($repo in 'mech3-re', 'mech3-pm-re', 'mech1-remake-re', 'mech1-re', 'inception-re', 'inception-remake-re', 'revenge-re') {
            [IO.File]::WriteAllText((Join-Path $w "api\$repo.json"), '[]', $Utf8) }
          $envs = @{ MW3_GAMES_API = (File-Url (Join-Path $w 'api')) + '/{repo}.json'; MW3_GAMES_DIR = (Join-Path $w 'games'); MW3_CATALOG_START = 'none'
                     MW3_NO_IMPORT = '1'; MW3_COUNTS_TO = 'http://127.0.0.1:9/hit'; APPDATA = (Join-Path $w 'appdata'); REKIT_OWN_TRAFFIC = '1'
                     MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_APP_ID = $TL; MW3_STAGE_AS_VERSION = '9.0.0'; MW3_UPDATE_STAGE = '1'
                     MW3_LAUNCHER_FRAMES = '300'; MW3_LAUNCHER_FRAMES_HOLD = 'checks,background'; SDL_VIDEO_DRIVER = 'dummy'; SDL_AUDIO_DRIVER = 'dummy' }
          $saved = @{}
          foreach ($k in $envs.Keys) { $saved[$k] = [Environment]::GetEnvironmentVariable($k, 'Process'); [Environment]::SetEnvironmentVariable($k, $envs[$k], 'Process') }
          try { $code = Start-Restricted $exe @('--write-dir', $wd, '--hidden', '--nosound') $w 'launcher' 180 }
          finally { foreach ($k in $envs.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k], 'Process') } }
          Start-Sleep -Seconds 5
          $log = Join-Path $wd 'mw3launcher.log'
          $text = if (Test-Path -LiteralPath $log) { Get-Content -Raw -Encoding UTF8 -LiteralPath $log } else { '' }
          $key = "HKLM:\$Uninstall\{$TL}_is1"
          Expect-All '24 the launcher as a standard user (all users)' ([ordered]@{
            'the token is a standard user''s (Administrators deny-only, Medium)' = $tokenOk
            'break: it cannot write a file in {app}' = $noWrite
            'the launcher ran and quit by itself (0)' = ($code -eq 0)
            'its log in its write folder' = ($text.Length -gt 0)
            'the newer launcher found' = $text.Contains('UPDATE AVAILABLE 9.0.1')
            'not staged, said why' = $text.Contains('not staged: an all-users install')
            'no Setup started' = -not $text.Contains('Setup started silently at exit')
            'nothing in {app} changed' = ((& $listing) -eq $appBefore)
            'still its version' = ((Get-ItemProperty $key).DisplayVersion -eq $Version) }) $text }
      25 { Log "case 25: a Setup stopped part way (BT-207), updating $PrevVersion to $Version`: this Setup writes the launcher last, so the old one is whole enough to open and update again, or the new one is all in; break: the Setup before BT-207"
          if (-not $Prev -or -not $PrevVersion) { throw 'case 25: -Prev and -PrevVersion, the earlier package' }
          $treeNew = Tree-Of $New25
          foreach ($mode in $(if ($Quick) { 'CURRENTUSER' } else { 'CURRENTUSER', 'ALLUSERS' })) {
            foreach ($which in $(if ($Quick) { 'new' } else { 'new', 'before' })) {
              if ($which -eq 'before' -and $mode -eq 'ALLUSERS') { continue }
              $order = @()
              foreach ($at in $(if ($Quick) { 'none', 'first' } elseif ($which -eq 'new') { 'none', 'first', 'middle', 'last but one', 'last' } else { 'none', 'first', 'launcher' })) {
                Uninstall-All
                $tag = "25 $which $mode, stopped after $at"
                $dir = Join-Path $PF "l25-$which-$mode-$($at.Replace(' ', ''))"
                Run-Setup $SetupPrev $mode $dir | Out-Null
                # What an earlier version left: files this one removes, a stopped Setup's, and look-alikes that stay.
                $gone = @('assets\launcher\sources.json', 'mw3import.exe', 'is-0A1B2C3D4E.tmp', 'assets\launcher\is-ZZZZZZZZZZ.tmp')
                $stay = @('is-mine.tmp', 'A Game\is-0A1B2C3D4E.tmp', 'A Game\mw3import.exe')
                foreach ($f in $gone + $stay) { New-Item -ItemType Directory -Force (Split-Path (Join-Path $dir $f)) | Out-Null; [IO.File]::WriteAllText((Join-Path $dir $f), 'x') }
                $after = switch ($at) { 'none' { '' } 'first' { $order[0] } 'middle' { $order[[int]($order.Count / 2)] } 'launcher' { 'mw3launcher.exe' } 'last but one' { $order[-2] } 'last' { $order[-1] } }
                $slog = Join-Path $Work "l25-$which-$mode-$($at.Replace(' ', '')).log"
                $p = Start-Process -FilePath $(if ($which -eq 'new') { $SetupStop } else { $SetupStopBefore }) -Wait -PassThru -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /$mode /DIR=`"$dir`" /LOG=`"$slog`" `"/STOPAFTER=$after`""
                $text = Get-Content -Raw -LiteralPath $slog
                if ($at -eq 'none') {
                  $order = @([regex]::Matches($text, 'file done: ([^\r\n]+)') | ForEach-Object { $_.Groups[1].Value })
                  Log "    $which, $mode`: $($order.Count) files, the last $($order[-1]); the launcher is number $([array]::IndexOf($order, 'mw3launcher.exe') + 1)"
                  $now = Tree-Of $dir
                  Expect-All $tag ([ordered]@{
                    'the new version all in' = -not (Tree-Diff $treeNew $now).Count
                    'files removed since: gone' = -not @($gone | Where-Object { Test-Path -LiteralPath (Join-Path $dir $_) } | Where-Object { $which -eq 'new' -or $_ -notlike '*is-*' }).Count
                    'look-alikes and a game''s files stay' = @($stay | Where-Object { Test-Path -LiteralPath (Join-Path $dir $_) }).Count -eq $stay.Count
                    "a stopped Setup's files gone (break: kept before BT-207)" = (Test-Path -LiteralPath (Join-Path $dir $gone[2])) -eq ($which -eq 'before')
                    'Restart Manager: nothing asked, no restart' = $p.ExitCode -eq 0 -and -not ($text -match 'Need to restart Windows\? Yes') }) $text
                  continue
                }
                $now = Tree-Of $dir; $v = (Get-Item -LiteralPath (Join-Path $dir 'mw3launcher.exe')).VersionInfo.ProductVersion.TrimStart('v')
                $left = @(Tree-Diff $treeNew $now); $kept = Test-Path -LiteralPath (Join-Path $dir $gone[0])
                Log "    stopped after $after (exit $($p.ExitCode)): the launcher is $v; $($left.Count) of the new version's $($treeNew.Count) files missing or old; sources.json there: $kept"
                if ($which -eq 'before') {
                  # The break: somewhere the Setup before BT-207 leaves the new launcher without its other files, or the old one without what it reads.
                  if ($v -eq $Version -and $left.Count) { $script:Fault25 += "after $after`: $($left.Count) files" }
                  if ($v -ne $Version -and -not $kept) { $script:Gone25 += $after }
                  if ($at -ne 'launcher') { continue }
                }
                # The next start: an older launcher finds the update, and its Setup (this one, whole) puts it in at the exit.
                $w = Join-Path $Work "w25-$which-$mode-$($at.Replace(' ', ''))"
                New-Item -ItemType Directory -Force (Join-Path $w 'pkg') | Out-Null
                $name = "BattleTech-Launcher-Setup-v$Version.exe"
                Copy-Item $Setup25 (Join-Path $w "pkg\$name")
                $fx = Update-Fixture $w "v$Version" @($name)
                $exe = Join-Path $dir 'mw3launcher.exe'; $wd = Join-Path $w 'wd'
                $envs = @{ MW3_UPDATE_API = $fx.Api; MW3_SOURCES_FILE = $fx.Sources; MW3_LAUNCHER_APP_ID = $TL; MW3_UPDATE_STAGE = '1'
                           MW3_LAUNCHER_FRAMES = '300'; MW3_LAUNCHER_FRAMES_HOLD = 'checks,background'; SDL_VIDEO_DRIVER = 'dummy'; SDL_AUDIO_DRIVER = 'dummy' }
                $r = Run-Launcher $exe $w $wd $envs 120
                $staged = Join-Path $wd "staged-setup\$name"
                $null = Wait-For { -not @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -ieq $staged }).Count } 120
                $r2 = Run-Launcher $exe $w $wd $envs 120
                $now = Tree-Of $dir
                $checks = [ordered]@{
                  'the launcher opened after it' = (-not $r.TimedOut) -and $r.Code -eq 0 -and $r.Log.Contains('first frame')
                  'and at the next start' = (-not $r2.TimedOut) -and $r2.Code -eq 0 -and $r2.Log.Contains('first frame')
                  'no game of this computer seen' = -not (($r.Log + $r2.Log) -match 'games: \S+: (found|linked) ') }
                if ($mode -eq 'CURRENTUSER') {
                  $checks['the new version all in'] = -not (Tree-Diff $treeNew $now).Count
                  if ($v -ne $Version) { $checks['by its own update'] = $r.Log.Contains("v$Version's Setup started silently at exit") }
                } elseif ($v -ne $Version) { $checks['UPDATE offered (all users: never by itself)'] = $r.Log.Contains("UPDATE AVAILABLE $Version") }
                if ($at -ne 'last' -and $mode -eq 'CURRENTUSER') {
                  $checks['files removed since, and the stopped Setup''s: gone'] = -not @($gone | Where-Object { Test-Path -LiteralPath (Join-Path $dir $_) }).Count
                  $checks['look-alikes and a game''s files stay'] = @($stay | Where-Object { Test-Path -LiteralPath (Join-Path $dir $_) }).Count -eq $stay.Count
                }
                if ($which -eq 'new') {
                  $checks['the old launcher until the last file'] = ($v -eq $Version) -eq ($at -eq 'last')
                  $checks['nothing old removed before it'] = $kept
                }
                if ($which -eq 'new' -or $v -ne $Version) { Expect-All $tag $checks $r.Log }
                else { $script:results += [pscustomobject]@{ Case = "$tag (break): never repaired"; Ok = [bool](Tree-Diff $treeNew $now).Count }
                       Log "    two starts later: $((Tree-Diff $treeNew $now).Count) files still missing or old, the launcher says: $(@($r2.Log -split "`n" | Select-String 'This is the newest')[0])" }
              }
            }
          }
          if ($Quick) { continue }
          $results += [pscustomobject]@{ Case = '25 break: the Setup before BT-207 leaves the new launcher without its files'; Ok = [bool]$Fault25.Count }
          $results += [pscustomobject]@{ Case = '25 break: and an old one without the files it reads'; Ok = [bool]$Gone25.Count }
          Log "    before BT-207: $($Fault25 -join '; '); sources.json already gone when stopped after: $($Gone25 -join ', ')"
          # Stopped by force in the middle of a file (a large one added): its is-*.tmp is there, and the next Setup removes it.
          Uninstall-All
          $dir = Join-Path $PF 'l25-force'
          Run-Setup $SetupPrev 'CURRENTUSER' $dir | Out-Null
          $sp = Start-Process -FilePath $SetupBig -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR=`"$dir`"" -PassThru
          $half = { @(Get-ChildItem -LiteralPath $dir -Recurse -Force -File -Filter 'is-*.tmp' -ErrorAction SilentlyContinue | Where-Object { $_.Length -gt 1MB }) }
          for ($i = 0; $i -lt 3000 -and -not (& $half).Count; $i++) { Start-Sleep -Milliseconds 5 }
          Get-CimInstance Win32_Process -Filter "ParentProcessId = $($sp.Id)" | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
          Stop-Process -Id $sp.Id -Force -ErrorAction SilentlyContinue
          Start-Sleep -Seconds 1
          $names = @((& $half) | ForEach-Object { $_.Name })
          $v = (Get-Item -LiteralPath (Join-Path $dir 'mw3launcher.exe')).VersionInfo.ProductVersion.TrimStart('v')
          $r = Run-Setup $Setup25 'CURRENTUSER' $dir
          Expect-All '25 stopped by force in the middle of a file' ([ordered]@{
            "its half file was there ($($names -join ', '))" = $names.Count -gt 0
            'the old launcher still there' = $v -eq $PrevVersion
            'the next Setup removed it' = -not @(Get-ChildItem -LiteralPath $dir -Recurse -Force -File -Filter 'is-*.tmp').Count
            'the new version all in' = -not (Tree-Diff $treeNew (Tree-Of $dir)).Count }) ''
          # And the uninstaller removes one (a Setup stopped, then the launcher uninstalled); break: the one before BT-207.
          foreach ($which in 'new', 'before') {
            Uninstall-All
            $dir = Join-Path $PF "l25-uninstall-$which"
            Run-Setup $(if ($which -eq 'new') { $Setup25 } else { $SetupPrev }) 'CURRENTUSER' $dir | Out-Null
            foreach ($f in 'is-0A1B2C3D4E.tmp', 'assets\launcher\is-ZZZZZZZZZZ.tmp', 'A Game\is-0A1B2C3D4E.tmp') { New-Item -ItemType Directory -Force (Split-Path (Join-Path $dir $f)) | Out-Null; [IO.File]::WriteAllText((Join-Path $dir $f), 'x') }
            Start-Process -FilePath (Get-ChildItem -LiteralPath $dir -Filter 'unins*.exe')[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait
            $null = Wait-For { -not (Test-Path -LiteralPath (Join-Path $dir 'mw3launcher.exe')) -and -not (Test-Path "HKCU:\$Uninstall\{$TL}_is1") } 60
            $left = (@(Get-ChildItem -LiteralPath $dir -Recurse -Force -File | ForEach-Object { $_.FullName.Substring($dir.Length + 1) }) | Sort-Object) -join ', '
            Expect-All "25 uninstalled ($which)" ([ordered]@{
              "files left: $left" = $(if ($which -eq 'new') { $left -eq 'A Game\is-0A1B2C3D4E.tmp' } else { $left.Contains('assets\launcher\is-ZZZZZZZZZZ.tmp') }) }) ''
          }
        }
      26 {
          if ((Split-Path -Leaf $Setup26['2.0.0']) -ne 'BattleTech-Launcher-v2.0.0-windows-setup.exe') { Log "  the Setup is named $($Setup26['2.0.0'])"; $script:results += [pscustomobject]@{ Case = '26 name'; Ok = $false } }
          $cache = Join-Path $TwinDir 'localappdata\mw3launcher'
          $outside = Join-Path $Work 'outside26'
          function Put26([string]$f) { New-Item -ItemType Directory -Force (Split-Path $f) | Out-Null; [IO.File]::WriteAllText($f, 'x') }
          function There26([string]$f) { return Test-Path -LiteralPath $f }
          foreach ($which in '2.0.0', 'fail', 'nochromium', 'nocache', 'noid', 'links') {
            Uninstall-All
            foreach ($d in $cache, $outside) { if (Test-Path -LiteralPath $d) { cmd /c rd /s /q "$d" } }
            $dir = Join-Path $PF "l26-$which"
            Run-Setup $Setup26['1.0.0'] 'CURRENTUSER' $dir | Out-Null
            # Beside it: a name that isn't ours, a game's folder, and links: the folder itself, and one inside ours.
            Put26 (Join-Path $dir 'chromium-mine\x'); Put26 (Join-Path $dir 'A Game\chromium-0.5.0\x'); Put26 (Join-Path $outside 'x')
            cmd /c mklink /J "$(Join-Path $dir 'chromium-0.9.0')" "$outside" | Out-Null
            cmd /c mklink /J "$(Join-Path $dir 'chromium-1.0.0\link')" "$outside" | Out-Null
            $r = Run-Setup $Setup26[$which] 'CURRENTUSER' $dir
            $old = There26 (Join-Path $dir 'chromium-1.0.0\launcher-window.exe')
            $kept = (There26 (Join-Path $dir 'chromium-mine\x')) -and (There26 (Join-Path $dir 'A Game\chromium-0.5.0\x')) -and (There26 (Join-Path $dir 'chromium-0.9.0')) -and (There26 (Join-Path $dir 'mw3launcher.exe'))
            $out = There26 (Join-Path $outside 'x')
            if ($which -eq 'fail') {
              Expect-All '26 a Setup that fails keeps the old Chromium' ([ordered]@{ 'it failed' = $r.Code -ne 0; 'the old one is there, whole' = $old -and (There26 (Join-Path $dir 'chromium-1.0.0\locales\en-US.pak')); 'and the rest' = $kept -and $out }) ''
              continue
            }
            $new = There26 (Join-Path $dir 'chromium-2.0.0\launcher-window.exe')
            $id = (New-Object -ComObject Shell.Application).Namespace((Join-Path $TwinDir 'user\programs')).ParseName("BattleTech $Twin.lnk").ExtendedProperty('System.AppUserModel.ID')
            Expect-All "26 the other version's folder ($which)" ([ordered]@{
              "the shortcut has the window's taskbar id (break noid: not)" = $(if ($which -eq 'noid') { -not $id } else { $id -eq 'mw3launcher' })
              'the new one is in' = $r.Code -eq 0 -and $new
              'the old one gone (break nochromium: not)' = $(if ($which -eq 'nochromium') { $old } else { -not (There26 (Join-Path $dir 'chromium-1.0.0')) })
              'nothing else' = $kept
              'nothing behind the links (break links: it went)' = $(if ($which -eq 'links') { -not $out } else { $out }) }) ''
            Put26 (Join-Path $outside 'x')
            # Uninstalled: the cache's own folders, and no other name or place.
            foreach ($f in 'window-0a1b2c3d\Default\x', 'window-ffffffff\x', 'window-0A1B2C3D9\x', 'window-mine\x', 'x') { Put26 (Join-Path $cache $f) }
            Put26 (Join-Path (Split-Path $cache) 'BattleTech\games\x'); Put26 (Join-Path (Split-Path $cache) 'window-0a1b2c3d\x')
            cmd /c mklink /J "$(Join-Path $cache 'window-00000000')" "$outside" | Out-Null
            Start-Process -FilePath (Get-ChildItem -LiteralPath $dir -Filter 'unins*.exe')[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait
            $null = Wait-For { -not (Test-Path "HKCU:\$Uninstall\{$TL}_is1") } 60
            $null = Wait-For { -not (There26 (Join-Path $dir 'unins000.exe')) } 60
            $gone = -not (There26 (Join-Path $cache 'window-0a1b2c3d')) -and -not (There26 (Join-Path $cache 'window-ffffffff'))
            Expect-All "26 uninstalled ($which)" ([ordered]@{
              "Chromium's cache gone (break nocache: not)" = $(if ($which -eq 'nocache') { -not $gone } else { $gone })
              'no other name in it' = (There26 (Join-Path $cache 'window-0A1B2C3D9\x')) -and (There26 (Join-Path $cache 'window-mine\x')) -and (There26 (Join-Path $cache 'x'))
              'nor beside it' = (There26 (Join-Path (Split-Path $cache) 'BattleTech\games\x')) -and (There26 (Join-Path (Split-Path $cache) 'window-0a1b2c3d\x'))
              'nothing behind a link' = There26 (Join-Path $outside 'x')
              'no Chromium left, and the folders that are not ours stay' = -not (There26 (Join-Path $dir 'chromium-2.0.0')) -and (There26 (Join-Path $dir 'chromium-mine\x')) -and (There26 (Join-Path $dir 'A Game\chromium-0.5.0\x')) }) ''
          }
          # A cache with nothing else in it goes whole, and so does the install's own folder.
          Uninstall-All
          foreach ($d in $cache, $outside) { if (Test-Path -LiteralPath $d) { cmd /c rd /s /q "$d" } }
          $dir = Join-Path $PF 'l26-whole'
          Run-Setup $Setup26['2.0.0'] 'CURRENTUSER' $dir | Out-Null
          Put26 (Join-Path $cache 'window-0a1b2c3d\x'); Put26 (Join-Path $dir 'chromium-2.0.0\debug.log')
          Start-Process -FilePath (Get-ChildItem -LiteralPath $dir -Filter 'unins*.exe')[0].FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait
          $null = Wait-For { -not (There26 $dir) } 60
          Expect-All '26 uninstalled, nothing else there' ([ordered]@{ 'the cache folder gone' = -not (There26 $cache); "the install's folder gone" = -not (There26 $dir) }) ''
        }
      27 { Log 'case 27: a Windows older than Chromium needs: refused, the launcher there as it was'
          function Files27([string]$at) { $t = @{}; foreach ($f in Get-ChildItem -LiteralPath $at -Recurse -Force -File -ErrorAction SilentlyContinue) { $t[$f.FullName] = "$((Get-FileHash -LiteralPath $f.FullName).Hash) $($f.LastWriteTimeUtc.Ticks)" }; return $t }
          function State27([string]$dir) {  # the install, the shortcuts, the family record, the registration
            $k = "HKCU:\$Uninstall\{$TL}_is1"
            return @{ Files = (Files27 $dir); Twin = (Files27 $TwinDir); Key = $(if (Test-Path $k) { ((Get-ItemProperty $k).PSObject.Properties | Where-Object { $_.Name -notlike 'PS*' } | ForEach-Object { "$($_.Name)=$($_.Value)" }) -join '|' } else { '' }) }
          }
          function Same27($a, $b) { return $a.Key -eq $b.Key -and @('Files', 'Twin' | Where-Object { $a[$_].Count -ne $b[$_].Count -or (Tree-Diff $a[$_] $b[$_]).Count }).Count -eq 0 }
          $words = 'This launcher needs Windows 10 version 1809 or later. Nothing was changed.'; $keep = 'If you have launcher 2.7.0, keep it: it goes on working on this Windows.'
          foreach ($v in '2.0.0', '3.0.0', 'break') {
            Uninstall-All
            $dir = Join-Path $PF "l27-$v"
            $r = Run-Setup $Setup27[$(if ($v -eq 'break') { $v } else { "old $v" })] 'CURRENTUSER' $dir
            $fresh = -not (Test-Path -LiteralPath $dir) -and -not (Test-Path "HKCU:\$Uninstall\{$TL}_is1")
            Run-Setup $Setup27[$(if ($v -eq '3.0.0') { '2.0.0' } else { '1.0.0' })] 'CURRENTUSER' $dir | Out-Null
            $was = State27 $dir
            if ($v -eq 'break') {
              $r = Run-Setup $Setup27[$v] 'CURRENTUSER' $dir
              Expect-All '27 break: without MinVersion it goes in' ([ordered]@{ 'where nothing was' = -not $fresh; 'and over the launcher there' = $r.Code -eq 0 -and -not (Same27 $was (State27 $dir)) }) ''
              continue
            }
            foreach ($more in '', ' /RELAUNCH', ' /AFTEREXIT') {  # by hand, by a launcher's UPDATE, at a launcher's end
              $r = Run-Setup $Setup27["old $v"] "CURRENTUSER$more" $dir
              $said = if (Test-Path -LiteralPath $r.Log) { [IO.File]::ReadAllText($r.Log) } else { '' }
              Expect-All "27 refused ($v$more)" ([ordered]@{
                'exit code 1' = $r.Code -eq 1
                'the words' = $said.Contains($words) -and $said.Contains($keep)
                'nothing made where there was no launcher' = $fresh
                'the launcher there, its shortcuts and its registration as they were' = $was.Files.Count -gt 5 -and $was.Key -and (Same27 $was (State27 $dir)) }) ''
            }
            # And the same Setup as it is shipped goes in.
            $r = Run-Setup $Setup27[$v] 'CURRENTUSER' $dir
            Expect-All "27 an ordinary update ($v)" ([ordered]@{
              'exit code 0' = $r.Code -eq 0
              'the new one in' = [IO.File]::ReadAllText((Join-Path $dir 'README.txt')) -eq $v
              'its Chromium there' = Test-Path -LiteralPath (Join-Path $dir 'chromium-2.0.0\launcher-window.exe')
              'registered' = (Get-ItemProperty "HKCU:\$Uninstall\{$TL}_is1").DisplayVersion -eq "v$v" }) ''
          }
        }
      # A number with no case (2026-11-28: "-File ... -Cases 18,19,20" reaches PowerShell 5.1 as one number, 181920,
      # and the run said "0 cases, 0 failed"): a failure, never a silent skip.
      default { Log "case ${c}: no such case (a list given through -File arrives as one number: call the script with &)"
                $script:results += [pscustomobject]@{ Case = "$c no such case"; Ok = $false } }
    }
    Watch-Case "case $c" $caseWatch
  }
} finally {
  Uninstall-All
  # The twins' update downloads, in the folder every launcher downloads into (the player's own is left).
  Remove-Item -LiteralPath (Join-Path $env:TEMP 'MW3-Rebuild-update\BattleTech-Launcher-Setup-9.0.1.exe') -Force -ErrorAction SilentlyContinue
  $bad = @()
  foreach ($s in $SavedList) {
    $f = Join-Path $LinkDirs[$s.Dir] $s.Name
    if (-not (Test-Path -LiteralPath $f) -or (Get-FileHash -LiteralPath $f).Hash -ne $s.Hash) { $bad += "$($s.Dir)\$($s.Name)" }
  }
  if ($RootHad -and (Get-FileHash -LiteralPath $RootRecord).Hash -ne $RootHash) { $bad += (Split-Path -Leaf $RootRecord) }
  if (-not $RootHad -and (Test-Path -LiteralPath $RootRecord)) { $bad += "$(Split-Path -Leaf $RootRecord) (left behind)" }
  if ($Tripped.Count) { $bad += $Tripped; Log "TRIPWIRE: a real name made in the twin's folders, or the real record changed: $(($Tripped | Select-Object -Unique) -join ', ')" }
  else { Log 'tripwire: no real-named shortcut made, the real record unchanged' }
  $whole = @(Watch-Diff $WatchAll (Watch-Lines $StandIns @() @('BattleTech')))
  if ($whole.Count) { $bad += "real places ($($whole.Count) lines)"; Log 'REAL PLACES CHANGED OVER THE RUN:'; $whole | ForEach-Object { Log "  $_" } }
  else { Log "real places unchanged over the run ($($WatchAll.Count) lines)" }
  if ($bad.Count) { Log "SHORTCUTS NOT PUT BACK: $($bad -join ', ') (copies in $Saved)" } else { Log "shortcuts put back: $($SavedList.Count), byte for byte" }
  # Every launcher's log of the run, the ones a Setup opened too: none found or linked a game outside -Work.
  $logs = @(Get-ChildItem -LiteralPath $Work -Recurse -File -Filter 'mw3launcher*.log' -ErrorAction SilentlyContinue)
  $seen = @($logs | Select-String -Pattern 'games: \S+: (found|the linked|link) ' | Where-Object { -not $_.Line.Contains($Work) })
  if ($seen.Count) { $bad += "games of this computer seen ($($seen.Count) lines)"; $seen | ForEach-Object { Log "  GAME SEEN: $($_.Path): $($_.Line)" } }
  else { Log "no game of this computer seen in $($logs.Count) launcher logs" }
  $sent = @($logs | Select-String -Pattern 'report: sent |counts?: .*http' | Where-Object { -not $_.Line.Contains('http://127.0.0.1:9/') })
  if ($sent.Count) { $bad += "sent to the site ($($sent.Count) lines)"; $sent | ForEach-Object { Log "  SENT: $($_.Path): $($_.Line)" } }
  foreach ($k in $RunEnvWas.Keys) { [Environment]::SetEnvironmentVariable($k, $RunEnvWas[$k], 'Process') }
  $RealAfter = Real-State
  if (Compare-Object @($RealBefore) @($RealAfter)) { Log 'THE REAL INSTALL CHANGED:'; Compare-Object @($RealBefore) @($RealAfter) | ForEach-Object { Log "  $($_.SideIndicator) $($_.InputObject)" } }
  else { Log "the real install unchanged ($($RealBefore.Count) lines)" }
}
$failed = @($results | Where-Object { -not $_.Ok })
Log ("{0} cases, {1} failed{2}" -f $results.Count, $failed.Count, $(if ($failed.Count) { ': ' + (($failed | ForEach-Object { $_.Case }) -join ', ') } else { '' }))
if ($failed.Count -or $bad.Count) { exit 1 }
exit 0
