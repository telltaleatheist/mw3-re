; The launcher's Windows installer for players: Inno Setup (jrsoftware.org, free), built by
; tools\windows\package.cmd from the package folder it has just made:
;   iscc /DAppVersion=<git describe> /DDist=<the package folder> /O<out dir> tools\windows\installer.iss
; It installs to the BattleTech family folder: the user's own Programs\BattleTech by default ("only for me"), or
; Program Files\BattleTech for all users (2026-11-28: one folder holding the launcher and a subfolder per game,
; program and install\ together, so a game installed on its own and by the launcher are one copy). With a
; Start-menu shortcut (a desktop one ticked by default) and an uninstaller. The launcher writes nothing there: the
; player's settings, saves and logs live in %APPDATA%\BattleTech, the games it downloads in
; %LOCALAPPDATA%\BattleTech\games (or where the player put them); the uninstaller leaves both alone. No file of the
; original game is in the installer.
;
; 2026-11-28 (docs/launcher.md, The launcher's Setup): its own AppId. Until then it shared {920C98A6-...} with
; MechWarrior 3 alone's Setup (mech3-re), and either one installed over the other. That old registration is read
; once, by the shape of its folder (MechWarrior 3 alone's Setup takes the other shape, never both):
;   - the launcher's (mw3launcher.exe, and no mw3.exe or else mw3pm.exe too: 1.2.4 and before carried the games):
;     taken over. Its folder under the old default name moves to BattleTech (the new files first, then the old
;     uninstaller); a folder the player chose is updated in place.
;   - MechWarrior 3 alone's (mw3.exe and no mw3pm.exe; 1.8.x carried the launcher and started it): left to that
;     game's own Setup. Only its bundled mw3launcher.exe goes, and its "MechWarrior 3" shortcuts are pointed at
;     its mw3.exe, so the game starts itself and its own update moves it.
;   - anything else: left alone, logged.
; This launcher's own registration in the other install mode (all users / only for me) is taken over the same way, so
; a player has one launcher; an all-users Setup elevated by another account's password reads and writes that
; account's own copy and family record (docs/launcher.md, Over the shoulder). Every step is logged (SetupLogging: %TEMP%\Setup Log <date>.txt). For checks: /DLauncherAppId=<guid> and
; /DSharedAppId=<guid> (no braces) stand in for the real ones; /DFailForTest makes the install fail after its files.
; A twin (a check's stand-in AppId) also takes /DTwin=<word>: its shortcuts, the family record and the update folder
; it knows get names no player's install has ("BattleTech <word>", battletech-root-<word>.txt), so a check never
; touches the player's own launcher. All or none: a stand-in AppId without /DTwin is refused.
; A twin also takes /DFamilyRootStandIn=<scratch>: its default folders are <scratch>\userpf\BattleTech (only for me)
; and <scratch>\commonpf\BattleTech (all users), chosen by the same logic as the real ones, and it refuses to install
; into or under the real ones, so a check never lands on a player's launcher. The real AppId refuses the define.

#ifndef AppVersion
  #define AppVersion "dev"
#endif
#ifndef Dist
  #error Give /DDist=<the package folder> (package.cmd does).
#endif
#ifndef Stem
  ; BattleTech-Launcher from 2.3.0 (MW3-Rebuild before: the release carries old-name copies once for 2.2.0's updater)
  #define Stem "BattleTech-Launcher"
#endif
#ifndef LauncherAppId
  #define LauncherAppId "5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3"
#endif
#ifndef SharedAppId
  ; Retired 2026-11-28: the launcher's and MechWarrior 3 alone's, before each had its own.
  #define SharedAppId "920C98A6-550D-41A3-839E-540B93B8F40D"
#endif
#if (LauncherAppId == "5C4ADD42-A118-4624-8CE2-61B0AEDE2BB3") != !Defined(Twin)
  #error A stand-in /DLauncherAppId goes with /DTwin=<word>, and /DTwin only with a stand-in AppId.
#endif
#if Defined(Twin) != Defined(FamilyRootStandIn)
  #error /DFamilyRootStandIn=<scratch> goes with /DTwin (a twin's default folders), and never with the real AppId.
#endif

; A package with Chromium (docs/launcher.md, The next launcher): the name of its folder, chromium-<version>, and the
; Setup's own name after the version.
#define ChromiumFound FindFirst(AddBackslash(Dist) + "chromium-*", faDirectory)
#if ChromiumFound
  #define Chromium FindGetFileName(ChromiumFound)
  ; Its window is another program's: the same id as the window's (page_launcher.cpp, app_id), or a pinned launcher and
  ; its open window are two taskbar buttons.
  #define TaskbarId '; AppUserModelID: "mw3launcher"'
  ; Chromium's oldest Windows: also the games list's `needs` (tools/package/next_offer.py reads it here). A twin may take
  ; another, to be refused.
  #ifndef MinWindows
    #define MinWindows "10.0.17763"
  #elif !Defined(Twin)
    #error /DMinWindows is for a twin.
  #endif
  #define MinWindowsName "Windows 10 version 1809"
#else
  #define TaskbarId ""
#endif

; The shortcut's name: BattleTech (2026-11-20), its comment naming the games for the Start menu's search.
#ifdef Twin
  #define Shortcut "BattleTech " + Twin
  #define ReadmeShortcut "BattleTech " + Twin + " - Read me"
  #define OldShortcut "MechWarrior 3 " + Twin
  #define OldReadmeShortcut "MechWarrior 3 Rebuild " + Twin + " - Read me"
  #define RootRecordName "battletech-root-" + Twin + ".txt"
  #define UpdateFolder "MW3-Rebuild-update-" + Twin
  #define ReopenHidden "--hidden --nosound"
#else
  #define Shortcut "BattleTech"
  #define ReadmeShortcut "BattleTech - Read me"
  ; MechWarrior 3's shortcuts before the combined package became BattleTech, and the old read-me's
  #define OldShortcut "MechWarrior 3"
  #define OldReadmeShortcut "MechWarrior 3 Rebuild - Read me"
  #define RootRecordName "battletech-root.txt"
  ; Where every launcher downloads its update's Setup before starting it (sdl_update.cpp)
  #define UpdateFolder "MW3-Rebuild-update"
  #define ReopenHidden ""
#endif
#define ShortcutComment "MechWarrior 3, Pirate's Moon and MechWarrior 1, rebuilt"
; The same in [Code]'s Pascal strings (the apostrophe doubled).
#define ShortcutCommentPas StringChange(ShortcutComment, "'", "''")

[Setup]
; The same AppId every version from 2026-11-28: a new installer upgrades this install in place.
AppId={{{#LauncherAppId}}
AppName=BattleTech launcher
AppVersion={#AppVersion}
AppVerName=BattleTech launcher {#AppVersion}
AppPublisher=BattleTech rebuilds (a fan project)
AppComments=The launcher for the rebuilt MechWarrior 3, Pirate's Moon and MechWarrior 1; each needs your own copy of the game.
; BattleTech, or where an earlier launcher was put by the player (DefaultDir); an upgrade of this AppId goes where it is.
DefaultDirName={code:DefaultDir}
; The folder page every time, an upgrade's too (the default hides it there),
; offering the folder already installed to.
DisableDirPage=no
DefaultGroupName=BattleTech
DisableProgramGroupPage=yes
; "Only for me" by default (the user's own Programs folder, no administrator rights); "all users" (Program Files)
; in the first dialog. An upgrade keeps the mode it was installed in.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#ifdef Chromium
; An older Windows is refused before anything else (exit code 1), in the words of WindowsVersionNotSupported below.
MinVersion={#MinWindows}
#endif
SetupIconFile=mw3.ico
UninstallDisplayIcon={app}\mw3launcher.exe
UninstallDisplayName=BattleTech launcher
#ifdef Small
; /DSmall: the package without Chromium's own files (package.cmd): only over a launcher that has them (ChromiumLacks).
OutputBaseFilename={#Stem}-{#AppVersion}-windows-setup-small
#elif Defined(Chromium)
OutputBaseFilename={#Stem}-{#AppVersion}-windows-setup
#else
OutputBaseFilename={#Stem}-Setup-{#AppVersion}
#endif
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
SetupLogging=yes
#if FileExists(AddBackslash(Dist) + "LICENSE.txt")
LicenseFile={#Dist}\LICENSE.txt
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; Never portable: the zip's portable.txt (and any user-data) stays out of the Setup (rekit/portable.h).
; BT-207: the launcher itself last, so a Setup stopped part way (a shutdown) leaves the old one, which updates again.
Source: "{#Dist}\*"; DestDir: "{app}"; Excludes: "\portable.txt,\user-data,\mw3launcher.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef FailForTest
Source: "{#Dist}\README.txt"; DestDir: "{app}"; DestName: "fail-for-test.txt"; BeforeInstall: FailForTest
#endif
Source: "{#Dist}\mw3launcher.exe"; DestDir: "{app}"; Flags: ignoreversion
#ifdef Small
Source: "{#Dist}\{#Chromium}\chromium-files.txt"; Flags: dontcopy
#endif

[Icons]
; The launcher is the shortcut (each game is its own download, docs/launcher.md, Games on demand).
Name: "{autoprograms}\{#Shortcut}"; Filename: "{app}\mw3launcher.exe"; WorkingDir: "{app}"; Comment: "{#ShortcutComment}"{#TaskbarId}
Name: "{autoprograms}\{#ReadmeShortcut}"; Filename: "{app}\README.txt"
Name: "{autodesktop}\{#Shortcut}"; Filename: "{app}\mw3launcher.exe"; WorkingDir: "{app}"; Comment: "{#ShortcutComment}"{#TaskbarId}; Tasks: desktopicon

[Run]
; ReopenHidden: a twin's launcher is hidden, as one with its window looks for the games installed on this computer (BT-207).
Filename: "{app}\mw3launcher.exe"; Parameters: "{#ReopenHidden}"; Description: "{cm:LaunchProgram,{#Shortcut}}"; Flags: nowait postinstall skipifsilent
; The launcher's own update (2026-11-29): it runs this Setup with /SILENT /RELAUNCH, so no page and no Launch box; the
; launcher opens again here, as the user who started the update (an all-users Setup runs elevated). The Setup a
; launcher starts at its exit (BT-136) opens it only when a start came while it ran (/REOPENIF, that start's note).
Filename: "{app}\mw3launcher.exe"; Parameters: "--after-update {#ReopenHidden}"; Flags: nowait postinstall runasoriginaluser; Check: OpenAgain

[UninstallDelete]
; Only what the installer put in {app}: the games' own subfolders there (each game's program and install\, put by
; the launcher or by the game's own Setup) stay, and so does the folder then; %APPDATA%\BattleTech stays too.
Type: dirifempty; Name: "{app}"

[Messages]
#ifdef Chromium
; 2.7.0 stays the newest launcher for these (docs/launcher.md, The next launcher).
WindowsVersionNotSupported=This launcher needs {#MinWindowsName} or later. Nothing was changed.%n%nIf you have launcher 2.7.0, keep it: it goes on working on this Windows.
#endif
UninstalledAll=%1 was removed from your computer.%n%nYour settings, pilots and saved games are kept in %APPDATA%\BattleTech, and the games the launcher downloaded in %LOCALAPPDATA%\BattleTech\games. Delete those folders to remove them too.

[Code]
const
  OldKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#SharedAppId}}_is1';
  OwnKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#LauncherAppId}}_is1';
  OldDefaultName = 'MechWarrior 3 Rebuild';
  { The family folder's record (the kit's DESIGN.md, The family folder): where the games and the launcher go by
    default, the last install's pick. UTF-8 key=value lines: root=, scope=user|all, by=, at=. }
  RootRecord = '{userappdata}\BattleTech\{#RootRecordName}';
  OldWait = 120;  { half-seconds for the old uninstaller to finish }

var
  OldFound: Boolean;    { an old registration was read }
  OldRoot: Integer;     { its hive }
  OldKeyAt: String;     { its key in that hive: OldKey, or <SID>\OldKey under HKU }
  OldDir, OldUninstaller, OldTasks: String;
  OldShape: String;     { 'launcher', 'alone', 'other' }
  Notes: String;        { said on the last page }

procedure Say(const S: String);
begin
  Log('BattleTech launcher Setup: ' + S);
end;

procedure Note(const S: String);
begin
  Say(S);
  if Notes <> '' then Notes := Notes + #13#10#13#10;
  Notes := Notes + S;
end;

// The launcher's own update asked to be opened again (/RELAUNCH, sdl_update.cpp), in a silent run only.
function RelaunchAsked: Boolean;
var
  I: Integer;
begin
  Result := False;
  if not WizardSilent then Exit;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/RELAUNCH') = 0 then Result := True;
end;

// Started by a launcher at its exit (BT-136, /AFTEREXIT), in a silent run only.
function AfterExit: Boolean;
var
  I: Integer;
begin
  Result := False;
  if not WizardSilent then Exit;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/AFTEREXIT') = 0 then Result := True;
end;

// A start of the launcher came while this Setup ran (BT-136): it left /REOPENIF's note and quit. Taken once.
function ReopenAsked: Boolean;
var
  ReopenNote: String;
begin
  Result := False;
  if not WizardSilent then Exit;
#ifdef NoReopen
  Exit;  { the check's break: the note never taken }
#endif
  ReopenNote := ExpandConstant('{param:REOPENIF|}');
  if (ReopenNote = '') or not FileExists(ReopenNote) then Exit;
  DeleteFile(ReopenNote);
  Say('a start of the launcher came while this Setup ran: it opens again');
  Result := True;
end;

function OpenAgain: Boolean;
begin
  Result := RelaunchAsked or ReopenAsked;
end;

// Started by a launcher's own update (2026-11-29): this Setup run from the folder every launcher downloads its
// update into, %TEMP%\{#UpdateFolder}, with this AppId already installed. A player never opens a Setup there, so
// its pages are skipped and the install goes to the copy's own folder and scope; the launcher opens again at the end.
// A launcher from 2.3.1 asks for this itself (/SILENT /RELAUNCH); this covers 2.3.0 and older, which start the
// Setup with no arguments. Run from anywhere else (Downloads), every page shows.
var
  LauncherUpdateKnown, LauncherUpdateIs: Boolean;
function LauncherUpdate(): Boolean;
var
  Dir, Temp: String;
begin
  if not LauncherUpdateKnown then begin
    LauncherUpdateKnown := True;
    Dir := RemoveBackslash(ExtractFileDir(ExpandConstant('{srcexe}')));
    Temp := RemoveBackslash(GetTempDir());
    LauncherUpdateIs := (CompareText(ExtractFileName(Dir), '{#UpdateFolder}') = 0) and
                        ((CompareText(ExtractFileDir(Dir), Temp) = 0) or (CompareText(ExtractFileName(ExtractFileDir(Dir)), 'Temp') = 0)) and
                        (RegKeyExists(HKCU, OwnKey) or RegKeyExists(HKLM, OwnKey));
    if LauncherUpdateIs then Say('started by a launcher''s update (' + Dir + ', this launcher installed): no pages');
  end;
  Result := LauncherUpdateIs;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := LauncherUpdate();
end;

function HiveName(Root: Integer): String;
begin
  if Root = HKCU then Result := 'HKCU' else if Root = HKU then Result := 'HKU' else Result := 'HKLM';
end;

// The account that started this Setup, when it is not this one (2026-11-30, over the shoulder): a standard user who
// types an administrator's name and password gets an all-users Setup run as that administrator, whose HKCU and
// userappdata are not the player's. ExecAsOriginalUser runs as the player: whoami's SID comes back through a file in
// a fresh folder under commonappdata (Users may create files there), the player's %APPDATA% from their own registry.
// The same account, or one it can't tell (Run as administrator: the original user is this one too): nothing changes,
// logged. docs/launcher.md, The launcher's Setup.
var
  StarterKnown: Boolean;
  StarterSid, StarterAppData, StarterSwap: String;

function CoCreateGuid(var Guid: TGUID): Integer; external 'CoCreateGuid@ole32.dll stdcall';

// A fresh GUID, '' if none: the hand-off folder's name, so no other local user can know it beforehand.
function NewGuid(): String;
var
  G: TGUID;
  I: Integer;
begin
  Result := '';
  if CoCreateGuid(G) <> 0 then exit;
  Result := Format('%.8x-%.4x-%.4x-', [G.D1, G.D2, G.D3]);
  for I := 0 to 7 do begin
    Result := Result + Format('%.2x', [G.D4[I]]);
    if I = 1 then Result := Result + '-';
  end;
end;

// A local account's SID (S-1-5-21-<digits and dashes>), or ''.
function AccountSid(const S: String): String;
var
  I: Integer;
begin
  Result := '';
  if (Length(S) < 12) or (Copy(S, 1, 9) <> 'S-1-5-21-') then exit;
  for I := 10 to Length(S) do
    if not (((S[I] >= '0') and (S[I] <= '9')) or (S[I] = '-')) then exit;
  Result := S;
end;

// whoami /user /fo csv /nh: one line, "name","S-1-5-21-...". Anything else (more lines, no such SID): ''.
function SidOf(const Text: String): String;
var
  Lines: TStringList;
  I, Count: Integer;
  Line: String;
begin
  Result := '';
  Lines := TStringList.Create;
  try
    Lines.Text := Text;
    Count := 0;
    for I := 0 to Lines.Count - 1 do
      if Trim(Lines[I]) <> '' then begin
        Count := Count + 1;
        Line := Trim(Lines[I]);
      end;
  finally
    Lines.Free;
  end;
  if Count <> 1 then exit;
  I := Pos('","', Line);
  if (I = 0) or (Copy(Line, Length(Line), 1) <> '"') then exit;
  Result := AccountSid(Copy(Line, I + 3, Length(Line) - I - 3));
end;

function OwnSid(): String;
var
  Output: TExecOutput;
  Code, I: Integer;
  Text: String;
begin
  Result := '';
  if not ExecAndCaptureOutput(ExpandConstant('{sys}\whoami.exe'), '/user /fo csv /nh', '', SW_HIDE, ewWaitUntilTerminated, Code, Output) or (Code <> 0) then exit;
  for I := 0 to GetArrayLength(Output.StdOut) - 1 do Text := Text + Output.StdOut[I] + #13#10;
  Result := SidOf(Text);
end;

// One of that account's folders (AppData, Desktop): its User Shell Folders value, %USERPROFILE% from the machine's
// profile list; Usual (under the profile) when the value is missing or names another variable; '' with no profile.
function ShellFolderOf(const Sid, Name, Usual: String): String;
var
  Profile: String;
begin
  Result := '';
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList\' + Sid, 'ProfileImagePath', Profile) then exit;
  StringChangeEx(Profile, '%SystemDrive%', ExpandConstant('{sd}'), True);
  Profile := RemoveBackslash(Profile);
  if RegQueryStringValue(HKU, Sid + '\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders', Name, Result) then
    StringChangeEx(Result, '%USERPROFILE%', Profile, True);
  if (Result = '') or (Pos('%', Result) > 0) then Result := Profile + '\' + Usual;
  Result := RemoveBackslash(Result);
end;

// True when another account started this Setup: StarterSid, StarterAppData and StarterSwap (the shared folder, removed
// at the end) are then set.
function Starter(): Boolean;
var
  Own, Sid, Guid, Swap, F: String;
  Raw: AnsiString;
  Code: Integer;
  Made: Boolean;
begin
  if not StarterKnown then begin
    StarterKnown := True;
    if IsAdminInstallMode then begin
      Own := OwnSid();
      Sid := '';
      Swap := '';
      Made := False;
      Guid := NewGuid();
      if Guid <> '' then begin
        Swap := ExpandConstant('{commonappdata}\BattleTech-setup-') + Guid;
        F := Swap + '\starter.txt';
        Made := CreateDir(Swap);  // never one that is there already
        try
          if Made and
             ExecAsOriginalUser(ExpandConstant('{cmd}'), '/s /c ""' + ExpandConstant('{sys}\whoami.exe') + '" /user /fo csv /nh > "' + F + '""', '',
                                SW_HIDE, ewWaitUntilTerminated, Code) and
             (Code = 0) and LoadStringFromFile(F, Raw) then Sid := SidOf(String(Raw));
        except
          Say('asking the account that started this Setup failed: ' + GetExceptionMessage);
        end;
      end;
      if (Own = '') or (Sid = '') then
        Say('the account that started this Setup: unknown (this one ' + Own + '); nothing else read')
      else if CompareText(Own, Sid) = 0 then
        Say('started by this account (' + Own + ')')
      else if not RegKeyExists(HKU, Sid) then
        Say('started by ' + Sid + ', whose registry is not loaded: nothing else read')
      else begin
        StarterAppData := ShellFolderOf(Sid, 'AppData', 'AppData\Roaming');
        if StarterAppData = '' then Say('started by ' + Sid + ', whose profile is not listed: nothing else read')
        else begin
          StarterSid := Sid;
          StarterSwap := Swap;
          Say('started by another account: ' + Sid + ' (its AppData ' + StarterAppData + '); this Setup runs as ' + Own);
        end;
      end;
      if Made and (StarterSwap = '') then DelTree(Swap, True, True, True);
    end;
  end;
  Result := StarterSid <> '';
end;

// The family record: that account's, when another one started this Setup.
function RootRecordPath(): String;
begin
  if Starter() then Result := StarterAppData + '\BattleTech\{#RootRecordName}'
  else Result := ExpandConstant(RootRecord);
end;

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

{ The recorded family folder, or '' (none, unreadable, or the other install mode's: an only-for-me install never
  defaults into an all-users folder it cannot write, nor an all-users one into a user's). }
function RecordedRoot(): String;
var
  Raw: AnsiString;
  Lines: TStringList;
  I: Integer;
  Root, Scope: String;
begin
  Result := '';
  if not LoadStringFromFile(RootRecordPath(), Raw) then exit;
  Lines := TStringList.Create;
  try
    Lines.Text := UTF8Decode(Raw);
    for I := 0 to Lines.Count - 1 do begin
      if Pos('root=', Lines[I]) = 1 then Root := Trim(Copy(Lines[I], 6, MaxInt));
      if Pos('scope=', Lines[I]) = 1 then Scope := Trim(Copy(Lines[I], 7, MaxInt));
    end;
  finally
    Lines.Free;
  end;
  if Root = '' then exit;
  if ((Scope = 'all') and not IsAdminInstallMode) or ((Scope = 'user') and IsAdminInstallMode) then begin
    Say('the recorded family folder ' + Root + ' is for ' + Scope + ' users: not this install mode''s');
    exit;
  end;
  Result := RemoveBackslash(Root);
end;

{ After an install: this folder is the family's, the default for every game and the launcher from now on. }
procedure WriteRoot();
var
  Lines: TArrayOfString;
  Path, Tmp, Scope: String;
  Code: Integer;
begin
  Path := RootRecordPath();
  Tmp := Path + '.tmp';
  if IsAdminInstallMode then Scope := 'all' else Scope := 'user';
  SetArrayLength(Lines, 4);
  Lines[0] := 'root=' + RemoveBackslash(ExpandConstant('{app}'));
  Lines[1] := 'scope=' + Scope;
  Lines[2] := 'by=launcher';
  Lines[3] := 'at=' + GetDateTimeString('yyyy/mm/dd', '-', ':');
  if Starter() then begin
    // Written by that account's own process, so the file is its own: copied from the shared folder.
    Tmp := StarterSwap + '\{#RootRecordName}';
    if SaveStringsToUTF8FileWithoutBOM(Tmp, Lines, False) and
       ExecAsOriginalUser(ExpandConstant('{cmd}'), '/s /c "(if not exist "' + ExtractFileDir(Path) + '" mkdir "' + ExtractFileDir(Path) + '") & copy /y "' +
                          Tmp + '" "' + Path + '.tmp" >nul && move /y "' + Path + '.tmp" "' + Path + '" >nul"', '', SW_HIDE, ewWaitUntilTerminated, Code) and
       (Code = 0) and FileExists(Path) then
      Say('the family folder recorded by the account that started this Setup: ' + Lines[0] + ' (' + Scope + ') in ' + Path)
    else
      Say('the family folder could not be recorded in ' + Path + ' by the account that started this Setup');
    exit;
  end;
  ForceDirectories(ExtractFileDir(Path));
  if SaveStringsToUTF8FileWithoutBOM(Tmp, Lines, False) and (not FileExists(Path) or DeleteFile(Path)) and RenameFile(Tmp, Path) then
    Say('the family folder recorded: ' + Lines[0] + ' (' + Scope + ')')
  else
    Say('the family folder could not be recorded in ' + Path);
end;

{ BattleTech in the install mode's Programs folder, or the recorded family folder; an earlier launcher's own folder
  when the player chose it. }
function DefaultDir(Param: String): String;
var
  Root: String;
begin
#ifdef FamilyRootStandIn
  if IsAdminInstallMode then Result := '{#FamilyRootStandIn}\commonpf\BattleTech'
  else Result := '{#FamilyRootStandIn}\userpf\BattleTech';
#else
  Result := ExpandConstant('{autopf}\BattleTech');
#endif
  if OldFound and (OldShape = 'launcher') and (CompareText(ExtractFileName(OldDir), OldDefaultName) <> 0) then begin
    Result := OldDir;
    Say('the earlier launcher''s folder was the player''s choice: updated in place, ' + OldDir);
    exit;
  end;
  Root := RecordedRoot();
  if Root <> '' then begin
    Result := Root;
    Say('the recorded family folder: ' + Root);
  end;
end;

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

#ifdef Twin
{ A twin never installs into or under a player's family folder (this account's Programs\BattleTech or Program
  Files\BattleTech), whatever its default or /DIR said: a real launcher may be there. }
function UnderDir(const Dir, Parent: String): Boolean;
begin
  Result := (CompareText(Dir, Parent) = 0) or (CompareText(Copy(Dir, 1, Length(Parent) + 1), Parent + '\') = 0);
end;

function TwinRefuses(): String;
var
  App: String;
begin
  Result := '';
  App := RemoveBackslash(ExpandConstant('{app}'));
  if UnderDir(App, ExpandConstant('{userpf}\BattleTech')) or UnderDir(App, ExpandConstant('{commonpf}\BattleTech')) then begin
    Result := 'a twin never installs into a player''s family folder: ' + App;
    Say(Result);
  end;
end;
#endif

{ BT-136 (12-18): a Setup a launcher started (its update, or at its exit) begins only once every launcher of this
  AppId has ended (each holds Local\<AppId>-running while it runs, sdl_update.cpp), so Restart Manager never finds one
  still closing (under /SUPPRESSMSGBOXES it would abort). Up to 60 s; then Restart Manager's own check, and the next
  start tries again (docs/launcher.md). Launchers before 2.5.4 hold none: no wait. /DNoLauncherWait: the check's break. }
procedure WaitForLaunchers();
var
  I: Integer;
begin
#ifndef NoLauncherWait
  if not WizardSilent or not (RelaunchAsked or AfterExit or LauncherUpdate()) then Exit;
  for I := 1 to 600 do begin
    if not CheckForMutexes('Local\{#LauncherAppId}-running') then begin
      if I > 1 then Say('the launcher has ended (waited ' + IntToStr((I - 1) * 100) + ' ms)');
      Exit;
    end;
    Sleep(100);
  end;
  Say('a launcher still runs after 60 s: Restart Manager''s check goes on');
#endif
end;

#ifdef Small
{ The first of Chromium's files the launcher in this folder lacks or has otherwise ("<sha256>  <path>" lines); '' none.
  The launcher looked too (small_update.cpp); this is for what changed since, and for a Setup started by hand. }
function ChromiumLacks(): String;
var
  Lines: TArrayOfString;
  I: Integer;
  P: String;
begin
  Result := 'chromium-files.txt';
  ExtractTemporaryFile('chromium-files.txt');
  if not LoadStringsFromFile(ExpandConstant('{tmp}\chromium-files.txt'), Lines) or (GetArrayLength(Lines) = 0) then exit;
  for I := 0 to GetArrayLength(Lines) - 1 do begin
    Result := Copy(Lines[I], 67, Length(Lines[I]));
    P := ExpandConstant('{app}\') + Result;
    StringChangeEx(P, '/', '\', True);
    if not FileExists(P) then exit;
    try
      if CompareText(GetSHA256OfFile(P), Copy(Lines[I], 1, 64)) <> 0 then exit;
    except
      exit;
    end;
  end;
  Result := '';
end;
#endif

function PrepareToInstall(var NeedsRestart: Boolean): String;
#ifdef Small
var
  Code: Integer;
#endif
begin
  Result := '';
  WaitForLaunchers();
#ifdef Twin
  Result := TwinRefuses();
#endif
#ifdef Small
  if Result <> '' then exit;
  Result := ChromiumLacks();
  if Result = '' then exit;
  Say('refused, nothing changed: ' + Result + ' is not what this update goes with');
  { The launcher that started this has gone: open it again, as it was. It noted that this small one was
    started (launcher-update-small.txt), so it gets the whole one next. }
  if OpenAgain() and FileExists(ExpandConstant('{app}\mw3launcher.exe')) then
    ExecAsOriginalUser(ExpandConstant('{app}\mw3launcher.exe'), '{#ReopenHidden}', ExpandConstant('{app}'), SW_SHOWNORMAL, ewNoWait, Code);
  Result := 'This Setup only updates a launcher that is in this folder already, and the one there is missing or was changed. Nothing was changed. Get {#Stem}-{#AppVersion}-windows-setup.exe instead: it installs all of it.';
#endif
end;

{ BT-207: a file a stopped Setup left half written: Inno's own name for one, is-<5 to 10 letters and digits>.tmp. }
function StoppedName(const Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  if (Length(Name) < 12) or (Length(Name) > 17) or (Copy(Name, 1, 3) <> 'is-') or (Copy(Name, Length(Name) - 3, 4) <> '.tmp') then exit;
  for I := 4 to Length(Name) - 4 do
    if not (((Name[I] >= '0') and (Name[I] <= '9')) or ((Name[I] >= 'A') and (Name[I] <= 'Z'))) then exit;
  Result := True;
end;

procedure RemoveStoppedIn(const Dir: String; Deep: Boolean);
var
  F: TFindRec;
begin
  if not FindFirst(Dir + '\*', F) then exit;
  try
    repeat
      if F.Attributes and FILE_ATTRIBUTE_REPARSE_POINT <> 0 then continue;
      if F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then begin
        if Deep and (F.Name <> '.') and (F.Name <> '..') then RemoveStoppedIn(Dir + '\' + F.Name, True);
      end else if StoppedName(F.Name) then begin
        if DeleteFile(Dir + '\' + F.Name) then Say('a stopped Setup''s file removed: ' + Dir + '\' + F.Name)
        else Say('a stopped Setup''s file could not be removed: ' + Dir + '\' + F.Name);
      end;
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

{ The folder itself and the package's own subfolders, never a game's beside them. }
procedure RemoveStoppedFiles();
var
  App: String;
begin
  App := RemoveBackslash(ExpandConstant('{app}'));
  RemoveStoppedIn(App, False);
  RemoveStoppedIn(App + '\assets', True);
  RemoveStoppedIn(App + '\licenses', True);
#ifdef Chromium
  RemoveStoppedIn(App + '\{#Chromium}', True);
#endif
end;

{ A folder and all in it. A link in it goes as a link: what it leads to is somebody else's. }
procedure RemoveTree(const Dir: String);
var
  F: TFindRec;
  Names: TStringList;  { each with what it is before it: f(ile), l(ink to a folder), d(irectory) }
  Name, Kind: String;
  I: Integer;
begin
  Names := TStringList.Create;
  try
    if FindFirst(Dir + '\*', F) then
      try
        repeat
          if F.Attributes and FILE_ATTRIBUTE_DIRECTORY = 0 then Kind := 'f'
          else if F.Attributes and FILE_ATTRIBUTE_REPARSE_POINT <> 0 then Kind := 'l'
          else Kind := 'd';
          if (F.Name <> '.') and (F.Name <> '..') then Names.Add(Kind + F.Name);
        until not FindNext(F);
      finally
        FindClose(F);
      end;
    for I := 0 to Names.Count - 1 do begin
      Kind := Copy(Names[I], 1, 1);
      Name := Dir + '\' + Copy(Names[I], 2, Length(Names[I]) - 1);
      if Kind = 'f' then DeleteFile(Name)
      else if Kind = 'l' then RemoveDir(Name)
      else RemoveTree(Name);
    end;
  finally
    Names.Free;
  end;
  RemoveDir(Dir);
end;

{ chromium-<numbers and dots>: the only names a package gives the folder. }
function ChromiumName(const Name: String): Boolean;
var
  I: Integer;
begin
  Result := (Copy(Name, 1, 9) = 'chromium-') and (Length(Name) > 9);
  for I := 10 to Length(Name) do
    if not (((Name[I] >= '0') and (Name[I] <= '9')) or (Name[I] = '.')) then Result := False;
end;

{ window-<8 of 0-9a-f>: one for each data folder a launcher has had (the kit's page_launcher.cpp, window_data). }
function CacheName(const Name: String): Boolean;
var
  I: Integer;
begin
  Result := (Copy(Name, 1, 7) = 'window-') and (Length(Name) = 15);
  for I := 8 to Length(Name) do
    if not (((Name[I] >= '0') and (Name[I] <= '9')) or ((Name[I] >= 'a') and (Name[I] <= 'f'))) then Result := False;
end;

{ The folders of those names in Dir, but Keep; never through a link. }
procedure RemoveOurs(const Dir: String; Caches: Boolean; const Keep: String);
var
  F: TFindRec;
  Names: TStringList;
  I: Integer;
begin
  Names := TStringList.Create;
  try
    if FindFirst(Dir + '\*', F) then
      try
        repeat
          if F.Attributes and FILE_ATTRIBUTE_DIRECTORY = 0 then continue;
          if (Caches and not CacheName(F.Name)) or (not Caches and not ChromiumName(F.Name)) or (CompareText(F.Name, Keep) = 0) then continue;
          if F.Attributes and FILE_ATTRIBUTE_REPARSE_POINT <> 0 then Say('a link, left as it is: ' + Dir + '\' + F.Name)
          else Names.Add(F.Name);
        until not FindNext(F);
      finally
        FindClose(F);
      end;
    for I := 0 to Names.Count - 1 do begin
      RemoveTree(Dir + '\' + Names[I]);
      if DirExists(Dir + '\' + Names[I]) then Say('not all of it could be removed: ' + Dir + '\' + Names[I])
      else Say('removed: ' + Dir + '\' + Names[I]);
    end;
  finally
    Names.Free;
  end;
end;

{ What Chromium kept for itself, this account's: nothing of the player's is in it. }
procedure RemoveCaches();
var
  Dir: String;
  F: TFindRec;
begin
  Dir := ExpandConstant('{localappdata}\mw3launcher');
  if not FindFirst(Dir, F) then exit;
  FindClose(F);
  if F.Attributes and FILE_ATTRIBUTE_REPARSE_POINT <> 0 then exit;
  RemoveOurs(Dir, True, '');
  RemoveDir(Dir);  // only when nothing else is in it
end;

{ BT-207: what earlier versions had and this one doesn't, removed once this one is all in ([InstallDelete] ran first,
  so a stopped Setup left the old launcher without them, 2.5.3 and before without the list of its update addresses).
  No name here may be a file this package ships. }
procedure RemoveEarlierFiles();
var
  App: String;
begin
  App := ExpandConstant('{app}\');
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
  { Another version's Chromium: this one's is in, and the launcher that uses it. }
#ifdef Chromium
  RemoveOurs(ExpandConstant('{app}'), False, '{#Chromium}');
#endif
end;

{ A real copy failure, as a full disk or a file in use would give: a folder where the file goes. Inno's own error
  then (Abort under /SUPPRESSMSGBOXES) rolls the install back; an exception here would only be logged. }
procedure FailForTest();
begin
  Say('FailForTest: a folder put where fail-for-test.txt goes, so its copy fails');
  ForceDirectories(ExpandConstant('{app}\fail-for-test.txt\in-the-way'));
end;

{ The old registration's hive writable by this install: the machine's needs administrator rights. }
function MayChange(): Boolean;
begin
  Result := IsAdminInstallMode or (OldRoot = HKCU);
end;

{ A shortcut pointed elsewhere only when it goes exactly to From. }
procedure Repoint(const Lnk, From, To_: String);
var
  Shell, S: Variant;
begin
  if not FileExists(Lnk) then exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    S := Shell.CreateShortcut(Lnk);
    if CompareText(S.TargetPath, From) <> 0 then exit;  { not ours: left alone, unlogged }
    S.TargetPath := To_;
    S.WorkingDirectory := ExtractFileDir(To_);
    S.Save;
    Say('shortcut ' + Lnk + ' now goes to ' + To_);
  except
    Say('shortcut ' + Lnk + ' could not be changed: ' + GetExceptionMessage);
  end;
end;

{ The player's taskbar pins to From, pointed at To_. }
procedure RepointPins(const From, To_: String);
var
  Dir: String;
  F: TFindRec;
begin
  Dir := ExpandConstant('{userappdata}\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar');
  if FindFirst(Dir + '\*.lnk', F) then begin
    try
      repeat
        Repoint(Dir + '\' + F.Name, From, To_);
      until not FindNext(F);
    finally
      FindClose(F);
    end;
  end;
end;

{ A launcher registration taken over: in place (its registration and uninstaller only; the files are this install's
  now), or moved (its own uninstaller run once this install is in, then this install's shortcuts made again: that
  uninstaller removes the shortcuts of the same names). What names it in the log and on the last page. }
procedure TakeOver(Root: Integer; const Key, Dir, Uninstaller, What: String; AsStarter: Boolean);
var
  App, Exe, Old: String;
  Code, I: Integer;
  Elevate: Boolean;
begin
  App := RemoveBackslash(ExpandConstant('{app}'));
  Exe := App + '\mw3launcher.exe';
  Old := Dir + '\mw3launcher.exe';
  Elevate := not (IsAdminInstallMode or (Root = HKCU));
  if Elevate and (CompareText(Dir, App) = 0) then begin
    Note('The ' + What + ' installed for all users is still registered for ' + Dir + '. Remove it in Settings > Apps (it needs administrator rights).');
    exit;
  end;
  if CompareText(Dir, App) = 0 then begin
    { Its uninstaller's files, unless they are this install's own (the same AppId keeps unins000; another gets unins001). }
    if (Uninstaller <> '') and (CompareText(ExtractFileDir(Uninstaller), Dir) = 0) and
       (CompareText(Uninstaller, ExpandConstant('{uninstallexe}')) <> 0) then begin
      DeleteFile(Uninstaller);
      DeleteFile(ChangeFileExt(Uninstaller, '.dat'));
      DeleteFile(ChangeFileExt(Uninstaller, '.msg'));
    end;
    if RegDeleteKeyIncludingSubkeys(Root, Key) then Say('the ' + What + '''s registration removed (the same folder)')
    else Say('the ' + What + '''s registration could not be removed');
    exit;
  end;
  if (Uninstaller = '') or not FileExists(Uninstaller) then begin
    Note('The ' + What + ' in ' + Dir + ' has no uninstaller; it was left there.');
    exit;
  end;
  if Elevate then begin
    { An all-users copy from an "only for me" install (every 2.2.0 player's): its uninstaller asks Windows for
      administrator rights, one prompt, said on the page first; declined, the note says how to remove it. }
    WizardForm.StatusLabel.Caption := 'Removing the ' + What + ' installed for all users: Windows asks for permission.';
    Say('asking Windows for rights to run the ' + What + '''s uninstaller (all users): ' + Uninstaller);
    if not ShellExec('runas', Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code) then begin
      Note('The ' + What + ' installed for all users is still in ' + Dir + ' (' + SysErrorMessage(Code) + '). Remove it in Settings > Apps.');
      exit;
    end;
  end else if AsStarter then begin
    // Its own uninstaller as its own account: it removes that account's shortcuts and registration.
    Say('running the ' + What + '''s uninstaller as the account that started this Setup: ' + Uninstaller);
    if not ExecAsOriginalUser(Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code) then begin
      Note('The ' + What + ' in ' + Dir + ' could not be removed (' + SysErrorMessage(Code) + '); remove it in Settings > Apps.');
      exit;
    end;
  end else begin
    Say('running the ' + What + '''s uninstaller: ' + Uninstaller);
    if not Exec(Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code) then begin
      Note('The ' + What + ' in ' + Dir + ' could not be removed (' + SysErrorMessage(Code) + '); remove it in Settings > Apps.');
      exit;
    end;
  end;
  { Inno's uninstaller goes on from a copy of itself in %TEMP%: waited for until its registration is gone. }
  I := 0;
  while RegKeyExists(Root, Key) and (I < OldWait) do begin
    Sleep(500);
    I := I + 1;
  end;
  if RegKeyExists(Root, Key) then Note('The ' + What + '''s uninstaller did not finish; ' + Dir + ' may still hold it.')
  else Say('the ' + What + ' removed from ' + Dir);
  if DirExists(Dir) then Say(Dir + ' still holds files that were not the launcher''s: left there');
  { This install's shortcuts, made again where that uninstaller took the same names away. }
  if not FileExists(ExpandConstant('{autoprograms}\{#Shortcut}.lnk')) then
    CreateShellLink(ExpandConstant('{autoprograms}\{#Shortcut}.lnk'), '{#ShortcutCommentPas}', Exe, '', App, '', 0, SW_SHOWNORMAL);
  if WizardIsTaskSelected('desktopicon') and not FileExists(ExpandConstant('{autodesktop}\{#Shortcut}.lnk')) then
    CreateShellLink(ExpandConstant('{autodesktop}\{#Shortcut}.lnk'), '{#ShortcutCommentPas}', Exe, '', App, '', 0, SW_SHOWNORMAL);
  // Pins are in the player's profile: this account's here; that account's are the launcher's to repoint at its start.
  if AsStarter then Say('that account''s taskbar pins to ' + Old + ' left as they are')
  else RepointPins(Old, Exe);
end;

{ This launcher installed in the other mode: an all-users install takes over this user's own copy, one launcher
  left. An only-for-me install leaves an all-users copy where it is (2026-11-29: it is every user's, so one user's
  install doesn't remove it), logged, with no permission asked. }
procedure TakeOverOtherMode();
var
  Root: Integer;
  Key, Dir, Uninstaller: String;
begin
  // Over the shoulder: the player's own copy (their HKU), as HKCU's would be had they an administrator's rights.
  if IsAdminInstallMode and Starter() then begin
    Key := StarterSid + '\' + OwnKey;
    if RegQueryStringValue(HKU, Key, 'Inno Setup: App Path', Dir) then begin
      if not RegQueryStringValue(HKU, Key, 'UninstallString', Uninstaller) then Uninstaller := '';
      Say('this launcher is also installed only for the account that started this Setup (HKU\' + StarterSid + '): ' + RemoveBackslash(Dir));
      TakeOver(HKU, Key, RemoveBackslash(Dir), RemoveQuotes(Uninstaller), 'BattleTech launcher (that account''s own)', True);
    end;
  end;
  if IsAdminInstallMode then Root := HKCU else Root := HKLM64;
  if not RegQueryStringValue(Root, OwnKey, 'Inno Setup: App Path', Dir) then begin
    if IsAdminInstallMode or not RegQueryStringValue(HKLM32, OwnKey, 'Inno Setup: App Path', Dir) then exit;
    Root := HKLM32;
  end;
  Dir := RemoveBackslash(Dir);
  if not IsAdminInstallMode then begin
    Say('this launcher is also installed for all users (' + HiveName(Root) + '): ' + Dir + ': kept, an install only for me leaves it');
    exit;
  end;
  if not RegQueryStringValue(Root, OwnKey, 'UninstallString', Uninstaller) then Uninstaller := '';
  Uninstaller := RemoveQuotes(Uninstaller);
  Say('this launcher is also installed in the other mode (' + HiveName(Root) + '): ' + Dir);
  TakeOver(Root, OwnKey, Dir, Uninstaller, 'BattleTech launcher (' + HiveName(Root) + ')', False);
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

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then RemoveStoppedFiles();
  if CurStep <> ssPostInstall then exit;
  { Nothing taken over unless this install is really in place. }
  if not FileExists(ExpandConstant('{app}\mw3launcher.exe')) then begin
    Say('this install has no mw3launcher.exe in ' + ExpandConstant('{app}') + ': nothing earlier taken over');
    exit;
  end;
  RemoveEarlierFiles();
  WriteRoot();
  TakeOverOtherMode();
  if not OldFound then exit;
  if OldShape = 'launcher' then TakeOver(OldRoot, OldKeyAt, OldDir, OldUninstaller, 'earlier BattleTech launcher', OldRoot = HKU)
  else if OldShape = 'alone' then HandOverAlone();
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then RemoveStoppedFiles();
  if CurUninstallStep <> usPostUninstall then exit;
  RemoveOurs(ExpandConstant('{app}'), False, '');
  RemoveCaches();
  RemoveDir(ExpandConstant('{app}'));  // [UninstallDelete]'s turn is over: only when it is empty now
end;

procedure DeinitializeSetup();
begin
  if StarterSwap <> '' then DelTree(StarterSwap, True, True, True);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpFinished) and (Notes <> '') then
    WizardForm.FinishedLabel.Caption := WizardForm.FinishedLabel.Caption + #13#10#13#10 + Notes;
  // A launcher's update: a page shown anyway (one ShouldSkipPage is not asked about) and the last one go on by
  // themselves, the last with its Launch box ticked, so the launcher opens again.
  if LauncherUpdate() and not WizardSilent and (CurPageID <> wpInstalling) then begin
    Say('a launcher''s update: page ' + IntToStr(CurPageID) + ' goes on by itself');
    // Posted, not called: a click made inside a page change (the next page's, nested in this one's) is ignored.
    PostMessage(WizardForm.NextButton.Handle, $00F5, 0, 0);  // BM_CLICK
  end;
end;
