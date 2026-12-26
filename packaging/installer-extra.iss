; What the BattleTech launcher's Setup does beside the kit's (extern/re-kit/tools/package/installer.iss): each part goes where that file
; says ";@ <its name>".
;
; Until 2026-11-28 the launcher shared the AppId {920C98A6-...} with MechWarrior 3 alone's Setup (mech3-re), and either one
; installed over the other. That old registration is read once, by the shape of its folder (docs/launcher.md, The launcher's Setup;
; MechWarrior 3 alone's Setup takes the other shape, never both):
;   - the launcher's (mw3launcher.exe, and no mw3.exe or else mw3pm.exe too: 1.2.4 and before carried the games):
;     taken over. Its folder under the old default name moves to BattleTech (the new files first, then the old
;     uninstaller); a folder the player chose is updated in place.
;   - MechWarrior 3 alone's (mw3.exe and no mw3pm.exe; 1.8.x carried the launcher and started it): left to that
;     game's own Setup. Only its bundled mw3launcher.exe goes, and its "MechWarrior 3" shortcuts are pointed at
;     its mw3.exe, so the game starts itself and its own update moves it.
;   - anything else: left alone, logged.
; For checks: /DSharedAppId=<guid> (no braces) stands in for the real one.

;@ defines
#ifndef SharedAppId
  ; Retired 2026-11-28: the launcher's and MechWarrior 3 alone's, before each had its own.
  #define SharedAppId "920C98A6-550D-41A3-839E-540B93B8F40D"
#endif
; 2.7.0 stays the newest launcher for an older Windows (docs/launcher.md, The next launcher).
#define OlderWindowsWords "%n%nIf you have launcher 2.7.0, keep it: it goes on working on this Windows."

;@ names
; MechWarrior 3's shortcuts before the combined package became BattleTech, and the old read-me's
#ifdef Twin
  #define OldShortcut "MechWarrior 3 " + Twin
  #define OldReadmeShortcut "MechWarrior 3 Rebuild " + Twin + " - Read me"
#else
  #define OldShortcut "MechWarrior 3"
  #define OldReadmeShortcut "MechWarrior 3 Rebuild - Read me"
#endif

;@ consts
  OldKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#SharedAppId}}_is1';
  OldDefaultName = 'MechWarrior 3 Rebuild';

;@ vars
  OldFound: Boolean;    { an old registration was read }
  OldRoot: Integer;     { its hive }
  OldKeyAt: String;     { its key in that hive: OldKey, or <SID>\OldKey under HKU }
  OldDir, OldUninstaller, OldTasks: String;
  OldShape: String;     { 'launcher', 'alone', 'other' }

;@ setup-starts
{ The old registration, wherever it is: the machine's (64- then 32-bit view), then the user's. }
function ReadOld(Root: Integer; const Key: String): Boolean;
begin
  Result := RegQueryStringValue(Root, Key, 'Inno Setup: App Path', OldDir);
  if not Result then exit;
  OldRoot := Root;
  OldKeyAt := Key;
  if not RegQueryStringValue(Root, Key, 'UninstallString', OldUninstaller) then OldUninstaller := '';
  OldUninstaller := RemoveQuotes(OldUninstaller);
  if not RegQueryStringValue(Root, Key, 'Inno Setup: Selected Tasks', OldTasks) then OldTasks := '';
end;

function ShapeOf(const Dir: String): String;
var
  Launcher, Mw3, Pm: Boolean;
begin
  Launcher := FileExists(AddBackslash(Dir) + 'mw3launcher.exe');
  Mw3 := FileExists(AddBackslash(Dir) + 'mw3.exe');
  Pm := FileExists(AddBackslash(Dir) + 'mw3pm.exe');
  if Launcher and ((not Mw3) or Pm) then Result := 'launcher'
  else if Mw3 and (not Pm) then Result := 'alone'
  else Result := 'other';
end;

function InitializeSetup(): Boolean;
begin
  Result := True;
  { One at a time: the first found is the one (x64 only, ArchitecturesAllowed). }
  OldFound := ReadOld(HKLM64, OldKey);
  if not OldFound then OldFound := ReadOld(HKLM32, OldKey);
  // Over the shoulder: the player's own (a 2.2.0 install only for them), before this administrator's.
  if not OldFound and IsAdminInstallMode and Starter() then OldFound := ReadOld(HKU, StarterSid + '\' + OldKey);
  if not OldFound then OldFound := ReadOld(HKCU, OldKey);
  if not OldFound then begin
    Say('no earlier registration {' + '{#SharedAppId}}');
    exit;
  end;
  OldDir := RemoveBackslash(OldDir);
  if DirExists(OldDir) then OldShape := ShapeOf(OldDir) else OldShape := 'other';
  Say('the earlier registration {' + '{#SharedAppId}} (' + HiveName(OldRoot) + '): ' + OldDir + ', shaped ' + OldShape);
  if OldShape = 'other' then Say('it is neither the launcher''s nor MechWarrior 3 alone''s: left alone');
end;

;@ default-folder
{ An earlier launcher's own folder when the player chose it. }
  if OldFound and (OldShape = 'launcher') and (CompareText(ExtractFileName(OldDir), OldDefaultName) <> 0) then begin
    Result := OldDir;
    Say('the earlier launcher''s folder was the player''s choice: updated in place, ' + OldDir);
    exit;
  end;

;@ pages
{ MechWarrior 3 alone's shortcuts are its own Setup's to remove: kept here (RemoveEarlierFiles), only repointed. }
function AloneShortcutsKept(): Boolean;
begin
  Result := OldFound and (OldShape = 'alone');
end;

procedure InitializeWizard();
begin
  { The desktop shortcut as the earlier launcher had it. }
  if OldFound and (OldShape = 'launcher') and (Pos('desktopicon', OldTasks) = 0) then WizardSelectTasks('!desktopicon');
end;

{ Not into MechWarrior 3 alone's folder or one of another shape: this install would remove their programs
  (RemoveEarlierFiles). }
function NextButtonClick(CurPageID: Integer): Boolean;
var
  Dir: String;
begin
  Result := True;
  if (CurPageID <> wpSelectDir) or not OldFound or (OldShape = 'launcher') then exit;
  Dir := RemoveBackslash(WizardDirValue());
  if CompareText(Dir, OldDir) = 0 then begin
    MsgBox(OldDir + ' holds another install (MechWarrior 3 or something else). Pick another folder; BattleTech is the usual one.', mbError, MB_OK);
    Result := False;
  end;
end;

;@ earlier-files
  { An earlier version's shortcuts: named MechWarrior 3 before the combined package became BattleTech, and the
    read-me's under the old name. }
  if not AloneShortcutsKept() then begin
    DeleteFile(ExpandConstant('{autoprograms}\{#OldShortcut}.lnk'));
    DeleteFile(ExpandConstant('{autodesktop}\{#OldShortcut}.lnk'));
    DeleteFile(ExpandConstant('{autoprograms}\{#OldReadmeShortcut}.lnk'));
  end;
  { sources.json, read by launchers before BT-94 and no longer shipped (BT-129). }
  DeleteFile(App + 'assets\launcher\sources.json');
  { The launcher alone over an earlier package that carried the games (1.2.4 and before, or MW3 alone): their
    programs go, so the launcher does not start an old copy beside it; it downloads each game into its own folder
    (docs/launcher.md, Games on demand). Settings, pilots, saves, mods and the copied game files are in %APPDATA%
    and stay. }
  DeleteFile(App + 'mw3.exe');
  DeleteFile(App + 'mw3import.exe');
  DeleteFile(App + 'mw3indeo.exe');
  DeleteFile(App + 'mw3pm.exe');
  DeleteFile(App + 'mw1.exe');
  DelTree(App + 'mw1data', True, True, True);
  { Elthial's MechWarrior (1989) port, which earlier packages could carry (opt-in): no package carries it now
    (launcher split b5), so this folder and THIRD-PARTY-MW1989.txt are removed only for older installs. }
  DelTree(App + 'MechWarrior1989', True, True, True);
  DeleteFile(App + 'README-MW1.txt');
  DeleteFile(App + 'THIRD-PARTY-MW1.txt');
  DeleteFile(App + 'THIRD-PARTY-MW1989.txt');
  DelTree(App + 'av*.dll', False, True, False);
  DelTree(App + 'sw*.dll', False, True, False);

;@ after-code
{ The old registration's hive writable by this install: the machine's needs administrator rights. }
function MayChange(): Boolean;
begin
  Result := IsAdminInstallMode or (OldRoot = HKCU);
end;

{ MechWarrior 3 alone's folder: only the launcher it carried goes, its shortcuts to the game itself. }
procedure HandOverAlone();
var
  Launcher, Game, Programs, Desktop: String;
begin
  Launcher := OldDir + '\mw3launcher.exe';
  Game := OldDir + '\mw3.exe';
  if not MayChange() then begin
    Say('MechWarrior 3 alone is installed for all users in ' + OldDir + ': its launcher left (no administrator rights here)');
    exit;
  end;
  if FileExists(Launcher) then begin
    if DeleteFile(Launcher) then Say('MechWarrior 3 alone''s own launcher removed: ' + Launcher)
    else Say('MechWarrior 3 alone''s own launcher could not be removed: ' + Launcher);
  end;
  if OldRoot = HKCU then begin
    Programs := ExpandConstant('{userprograms}');
    Desktop := ExpandConstant('{userdesktop}');
  end else if OldRoot = HKU then begin
    Programs := StarterAppData + '\Microsoft\Windows\Start Menu\Programs';
    Desktop := ShellFolderOf(StarterSid, 'Desktop', 'Desktop');
  end else begin
    Programs := ExpandConstant('{commonprograms}');
    Desktop := ExpandConstant('{commondesktop}');
  end;
  Repoint(Programs + '\{#OldShortcut}.lnk', Launcher, Game);
  Repoint(Desktop + '\{#OldShortcut}.lnk', Launcher, Game);
  if OldRoot = HKU then Say('that account''s taskbar pins to ' + Launcher + ' left as they are')
  else RepointPins(Launcher, Game);
end;

;@ installed
  if not OldFound then exit;
  if OldShape = 'launcher' then TakeOver(OldRoot, OldKeyAt, OldDir, OldUninstaller, 'earlier BattleTech launcher', OldRoot = HKU)
  else if OldShape = 'alone' then HandOverAlone();
