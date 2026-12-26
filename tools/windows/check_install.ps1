# Checks a BattleTech launcher install after a Setup run (packaging/installer-extra.iss and the kit's installer.iss; docs/launcher.md, The
# launcher's Setup): what is registered where, the files, the shortcuts, the earlier registration's fate, and that the
# program starts (--version). One line per check; exit 1 when one fails.
# -Breaks also runs each check against a wrong expectation (another hive, another folder, the other count) and fails
# when one of those passes: a check that cannot fail checks nothing.
#
#   check_install.ps1 -Hive HKLM -Dir "C:\Program Files\BattleTech" -Version 2.3.0 -OldGone -Desktop -Breaks
#   check_install.ps1 -Hive HKCU -Dir "$env:LOCALAPPDATA\Programs\BattleTech" -Version 2.3.0 -OldDirGone <old folder>
#   check_install.ps1 -Hive None -Dir <portable folder> -Version 2.3.0 -Portable
#   check_install.ps1 -Hive None -Failed -OldDir <old folder> -SetupLog <log> -LogText FailForTest
#   check_install.ps1 ... -AloneKept <MW3 alone's folder>          (its launcher gone, its shortcuts to mw3.exe)
#   check_install.ps1 ... -Mw3AppId <guid> -Mw3Dir <folder>        (the chain: MechWarrior 3's own registration)
#   check_install.ps1 ... -OtherKept      (a just-me Setup over an all-users copy: that copy stays)
#   check_install.ps1 ... -Recorded       (the family folder's record names -Dir, scope by -Hive)
# -LauncherAppId / -SharedAppId: the GUIDs (no braces) a test build was made with (/DLauncherAppId= /DSharedAppId=).
param(
  [string]$LauncherAppId = '5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3',
  [string]$SharedAppId = '920C98A6-550D-41A3-839E-540B93B8F40D',
  [ValidateSet('HKLM', 'HKCU', 'None')][string]$Hive = 'HKLM',
  [string]$Dir,
  [string]$Version,
  [switch]$Desktop,
  [switch]$OtherKept,
  [switch]$Recorded,
  [switch]$OldGone,
  [string]$OldDirGone,
  [string]$OldDir,
  [string]$AloneKept,
  [switch]$Portable,
  [switch]$Failed,
  [string]$SetupLog,
  [string]$LogText,
  [string]$Mw3AppId,
  [string]$Mw3Dir,
  [string]$Shortcut = 'BattleTech',         # a twin's: 'BattleTech <word>' (installer.iss /DTwin)
  [string]$OldShortcut = 'MechWarrior 3',   # likewise 'MechWarrior 3 <word>'
  [string]$RootRecord = (Join-Path $env:APPDATA 'BattleTech\battletech-root.txt'),  # a twin's: battletech-root-<word>.txt
  [switch]$Breaks,
  [string]$TwinDir   # a twin_safe twin's (Twin-Iss -ByMode): its Start menus, desktops and taskbar pins are under it
)
$ErrorActionPreference = 'Stop'
$Uninstall = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall'

function Trim-Dir([string]$p) { if ($p) { return $p.TrimEnd('\') } return $p }
function Same([string]$a, [string]$b) { return (Trim-Dir $a) -ieq (Trim-Dir $b) }

# The registration's folder in a hive (HKLM: the 64-bit view, then the 32-bit one), or $null.
function Reg-Dir([string]$hive, [string]$guid) {
  $paths = if ($hive -eq 'HKCU') { @("HKCU:\$Uninstall\{$guid}_is1") }
           else { @("HKLM:\$Uninstall\{$guid}_is1", "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\{$guid}_is1") }
  foreach ($p in $paths) {
    if (Test-Path $p) { return Trim-Dir (Get-ItemProperty $p).'Inno Setup: App Path' }
  }
  return $null
}
function Reg-Hive([string]$guid) {
  foreach ($h in 'HKLM', 'HKCU') { if (Reg-Dir $h $guid) { return $h } }
  return $null
}
function Other([string]$hive) { if ($hive -eq 'HKLM') { return 'HKCU' } return 'HKLM' }

$Shell = New-Object -ComObject WScript.Shell
function Lnk-Target([string]$lnk) {
  if (-not (Test-Path -LiteralPath $lnk)) { return $null }
  return $Shell.CreateShortcut($lnk).TargetPath
}
function Programs([string]$hive) {
  if ($TwinDir) { return Join-Path $TwinDir $(if ($hive -eq 'HKCU') { 'user\programs' } else { 'common\programs' }) }
  if ($hive -eq 'HKCU') { return [Environment]::GetFolderPath('Programs') }
  return [Environment]::GetFolderPath('CommonPrograms')
}
function Desktop-Dir([string]$hive) {
  if ($TwinDir) { return Join-Path $TwinDir $(if ($hive -eq 'HKCU') { 'user\desktop' } else { 'common\desktop' }) }
  if ($hive -eq 'HKCU') { return [Environment]::GetFolderPath('DesktopDirectory') }
  return [Environment]::GetFolderPath('CommonDesktopDirectory')
}
function Pins-To([string]$exe) {
  $d = Join-Path $(if ($TwinDir) { Join-Path $TwinDir 'appdata' } else { $env:APPDATA }) 'Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar'
  if (-not (Test-Path $d)) { return 0 }
  return @(Get-ChildItem -LiteralPath $d -Filter *.lnk | Where-Object { Same (Lnk-Target $_.FullName) $exe }).Count
}
function Version-Of([string]$exe) {
  if (-not (Test-Path -LiteralPath $exe)) { return '' }
  $out = Join-Path $env:TEMP ("check_install_" + [guid]::NewGuid().ToString('N') + ".txt")
  $p = Start-Process -FilePath $exe -ArgumentList '--version' -RedirectStandardOutput $out -NoNewWindow -PassThru
  if (-not $p.WaitForExit(30000)) { $p.Kill(); return '(no answer in 30 s)' }
  $v = (Get-Content -LiteralPath $out -Raw -ErrorAction SilentlyContinue)
  Remove-Item -LiteralPath $out -ErrorAction SilentlyContinue
  if ($v) { return $v.Trim() } return ''
}

# Each check: a name, a test taking the expected value, the expected value and a wrong one (for -Breaks).
$checks = New-Object System.Collections.ArrayList
function Add-Check([string]$name, [scriptblock]$test, $right, $wrong) {
  [void]$checks.Add([pscustomobject]@{ Name = $name; Test = $test; Right = $right; Wrong = $wrong })
}

if ($Hive -ne 'None') {
  Add-Check 'registered in its hive, at its folder' { param($x) Same (Reg-Dir $x[0] $LauncherAppId) $x[1] } @($Hive, $Dir) @((Other $Hive), $Dir)
  if ($OtherKept) {
    # A just-me Setup over an all-users copy: no rights to change it, so it stays (and the last page says so).
    Add-Check 'the other mode''s copy kept' { param($g) [bool](Reg-Dir (Other $Hive) $g) } $LauncherAppId $SharedAppId
  } else {
    Add-Check 'one launcher registration (none in the other hive)' { param($h) -not (Reg-Dir $h $LauncherAppId) } (Other $Hive) $Hive
  }
  Add-Check 'its uninstaller in its folder' { param($d) @(Get-ChildItem -LiteralPath $d -Filter 'unins*.exe' -ErrorAction SilentlyContinue).Count -ge 1 } $Dir "$Dir-wrong"
  Add-Check 'Start-menu shortcut to it' { param($t) Same (Lnk-Target (Join-Path (Programs $Hive) "$Shortcut.lnk")) $t } "$Dir\mw3launcher.exe" "$Dir-wrong\mw3launcher.exe"
  if ($Desktop) {
    Add-Check 'desktop shortcut to it' { param($t) Same (Lnk-Target (Join-Path (Desktop-Dir $Hive) "$Shortcut.lnk")) $t } "$Dir\mw3launcher.exe" "$Dir-wrong\mw3launcher.exe"
  }
}
if ($Dir) {
  Add-Check 'the launcher there, no game program beside it' { param($d) (Test-Path -LiteralPath "$d\mw3launcher.exe") -and -not (Test-Path -LiteralPath "$d\mw3.exe") -and -not (Test-Path -LiteralPath "$d\mw3pm.exe") } $Dir "$Dir-wrong"
  if ($Version) {
    Add-Check "starts and says its version ($Version)" { param($v) (Version-Of "$Dir\mw3launcher.exe") -like "*$v*" } $Version "$Version-wrong"
  }
}
if ($Recorded) {
  # %APPDATA%\BattleTech\battletech-root.txt (UTF-8 key=value; the kit's DESIGN.md, The family folder), or a twin's.
  function Record-Says([string]$key) {
    $f = $RootRecord
    if (-not (Test-Path -LiteralPath $f)) { return $null }
    foreach ($l in [IO.File]::ReadAllLines($f, [Text.Encoding]::UTF8)) { if ($l.StartsWith("$key=")) { return $l.Substring($key.Length + 1) } }
    return $null
  }
  $scope = if ($Hive -eq 'HKLM') { 'all' } else { 'user' }
  Add-Check 'the family folder recorded (root, scope)' { param($d) (Same (Record-Says 'root') $d) -and ((Record-Says 'scope') -eq $scope) } $Dir "$Dir-wrong"
}
if ($Portable) {
  Add-Check 'portable: no uninstaller, no registration at it' { param($n) (@(Get-ChildItem -LiteralPath $Dir -Filter 'unins*.exe' -ErrorAction SilentlyContinue).Count + @('HKLM', 'HKCU' | Where-Object { Same (Reg-Dir $_ $LauncherAppId) $Dir }).Count) -eq $n } 0 1
  Add-Check 'portable: no update leftovers' { param($n) @(Get-ChildItem -LiteralPath $Dir -Recurse -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -like '*.update-old*' -or $_.Name -eq '.launcher-update' }).Count -eq $n } 0 1
}
if ($OldGone) {
  Add-Check 'the earlier shared registration gone' { param($g) -not (Reg-Hive $g) } $SharedAppId $(if ($Hive -ne 'None') { $LauncherAppId } else { 'none' })
}
if ($OldDirGone) {
  Add-Check 'the earlier launcher''s folder gone' { param($d) -not (Test-Path -LiteralPath "$d\mw3launcher.exe") } $OldDirGone $Dir
  Add-Check 'no taskbar pin to the earlier launcher' { param($n) (Pins-To "$OldDirGone\mw3launcher.exe") -eq $n } 0 1
}
if ($AloneKept) {
  $aloneHive = Reg-Hive $SharedAppId
  Add-Check 'MechWarrior 3 alone kept (its registration, its mw3.exe), its launcher gone' { param($d) $aloneHive -and (Same (Reg-Dir $aloneHive $SharedAppId) $d) -and (Test-Path -LiteralPath "$d\mw3.exe") -and -not (Test-Path -LiteralPath "$d\mw3launcher.exe") } $AloneKept "$AloneKept-wrong"
  if ($aloneHive) {
    Add-Check 'MechWarrior 3 alone''s Start-menu shortcut to its mw3.exe' { param($t) Same (Lnk-Target (Join-Path (Programs $aloneHive) "$OldShortcut.lnk")) $t } "$AloneKept\mw3.exe" "$AloneKept\mw3launcher.exe"
  }
}
if ($Failed) {
  Add-Check 'failed: no new registration anywhere' { param($g) -not (Reg-Hive $g) } $LauncherAppId $SharedAppId
  Add-Check 'failed: the earlier launcher where it was, registered' { param($d) (Test-Path -LiteralPath "$d\mw3launcher.exe") -and (Same (Reg-Dir (Reg-Hive $SharedAppId) $SharedAppId) $d) } $OldDir "$OldDir-wrong"
  if ($Version) {
    Add-Check 'failed: the earlier launcher still starts' { param($d) (Version-Of "$d\mw3launcher.exe") -ne '' } $OldDir "$OldDir-wrong"
  }
}
if ($SetupLog -and $LogText) {
  Add-Check "Setup's log says '$LogText'" { param($t) (Get-Content -LiteralPath $SetupLog -Raw) -like "*$t*" } $LogText "$LogText-not-in-the-log"
}
if ($Mw3AppId) {
  Add-Check 'MechWarrior 3''s own registration, at its folder with mw3.exe and no launcher' { param($d) $h = Reg-Hive $Mw3AppId; $h -and (Same (Reg-Dir $h $Mw3AppId) $d) -and (Test-Path -LiteralPath "$d\mw3.exe") -and -not (Test-Path -LiteralPath "$d\mw3launcher.exe") } $Mw3Dir "$Mw3Dir-wrong"
  $mw3Hive = Reg-Hive $Mw3AppId
  if ($mw3Hive) {
    Add-Check 'MechWarrior 3''s Start-menu shortcut to its mw3.exe' { param($t) Same (Lnk-Target (Join-Path (Programs $mw3Hive) 'MechWarrior 3.lnk')) $t } "$Mw3Dir\mw3.exe" "$Mw3Dir\mw3launcher.exe"
  }
}

$nFailed = 0
$nUnbroken = 0
foreach ($c in $checks) {
  $ok = $false
  try { $ok = [bool](& $c.Test $c.Right) } catch { Write-Output "  ($($_.Exception.Message))" }
  if ($ok) { Write-Output "ok    $($c.Name)" } else { Write-Output "FAIL  $($c.Name)"; $nFailed++ }
  if ($Breaks) {
    $bad = $false
    try { $bad = [bool](& $c.Test $c.Wrong) } catch { $bad = $false }
    if ($bad) { Write-Output "UNBROKEN  $($c.Name): passes with '$($c.Wrong)' too"; $nUnbroken++ }
    else { Write-Output "  break caught: $($c.Name)" }
  }
}
Write-Output ("{0} checks, {1} failed{2}" -f $checks.Count, $nFailed, $(if ($Breaks) { ", $nUnbroken passed a wrong expectation" } else { '' }))
if ($nFailed -or $nUnbroken) { exit 1 }
exit 0
