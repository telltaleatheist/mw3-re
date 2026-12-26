# For rehearse_the_way.py on Windows. Never a real AppId, never a real place: the kit's tools/windows/twin_safe.ps1.
#   build <installer.iss> <the launcher's folder> <version> <to> [small]   a release's Setup as a twin, into <to>
#   watch <to.txt> <folder>...                                             every real place a twin could write, and those folders
param([Parameter(Mandatory)][string]$Do, [string]$A, [string]$B, [string]$C, [string]$D, [string]$E)
$ErrorActionPreference = 'Stop'
$Kit = "$PSScriptRoot\..\..\extern\re-kit\tools"
. "$Kit\windows\twin_safe.ps1"
$ids = '5EC0FFEE-B189-4000-8000-0000000000A1', '5EC0FFEE-B189-4000-8000-0000000000A2'
if ($Do -eq 'watch') {
  $l = Watch-Lines $ids @("$env:LOCALAPPDATA\Programs\BattleTech", "$env:ProgramFiles\BattleTech", "$env:ProgramFiles\MechWarrior 3 Rebuild", "$env:LOCALAPPDATA\mw3launcher", "$env:LOCALAPPDATA\BattleTech") @('BattleTech')
  [IO.File]::WriteAllLines($A, [string[]]@($l)); exit 0
}
$at = Split-Path $D
New-Item -ItemType Directory -Force "$at\iss", "$at\twin", "$at\family", $D | Out-Null
& python -I "$Kit\package\parts.py" ico "$at\iss\mw3.ico"  # beside an earlier .iss, which names it so
if ($LASTEXITCODE) { exit 1 }
$iss = "$at\iss\$C.iss"
[IO.File]::WriteAllText($iss, (Twin-Iss ([IO.File]::ReadAllText($A)) "$at\twin" -ByMode -Families 'BattleTech'))
$iscc = @((Get-Command iscc -ErrorAction SilentlyContinue).Source, "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" | Where-Object { $_ -and (Test-Path $_) })[0]
$args_ = @('/Qp', "/DAppVersion=$C", "/DDist=$B", "/DLauncherAppId=$($ids[0])", "/DSharedAppId=$($ids[1])", '/DTwin=way', "/DFamilyRootStandIn=$at\family", "/O$D")
if ($E -eq 'small') { $args_ += '/DSmall' }
$ErrorActionPreference = 'Continue'; $said = & $iscc @args_ $iss 2>&1; $code = $LASTEXITCODE
if ($code) { $said | Select-Object -Last 8; exit 1 }
(Get-ChildItem "$D\*.exe")[0].FullName
