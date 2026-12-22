; Trình cài đặt LTAKey. Chạy qua package.ps1, script đó truyền Version và Stage.
#ifndef Version
  #error Hay chay package.ps1
#endif

[Setup]
AppId={{B7D0B0B4-3C0F-4E53-9A53-2D1E7F64C8A5}
AppName=LTAKey
AppPublisher=LTA
AppVersion={#Version}
AppVerName=LTAKey {#Version}
VersionInfoVersion={#Version}
; Cài cho riêng người dùng: LTAKey lưu cài đặt cạnh file chạy nên thư mục phải ghi được
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\LTAKey
DisableProgramGroupPage=yes
DisableDirPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile={#Stage}\LICENSE.txt
SetupIconFile=..\app\LTAKey.ico
UninstallDisplayIcon={app}\LTAKey.exe
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
OutputBaseFilename=LTAKey-{#Version}-setup

[Languages]
Name: "vi"; MessagesFile: "compiler:Default.isl,TiengViet.isl"

[Tasks]
Name: "autostart"; Description: "Khởi động cùng Windows"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: "ime"; Description: "Cài và dùng cơ chế IME của Windows (cần quyền admin)"; Flags: unchecked

[Files]
; Bảng gõ tắt là của người dùng: không ghi đè, không tự xoá
Source: "{#Stage}\macro.txt"; DestDir: "{app}"; Flags: onlyifdoesntexist uninsneveruninstall
Source: "{#Stage}\*"; Excludes: "\macro.txt"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{userprograms}\LTAKey"; Filename: "{app}\LTAKey.exe"
Name: "{userdesktop}\LTAKey"; Filename: "{app}\LTAKey.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "LTAKey"; ValueData: """{app}\LTAKey.exe"" --startup"; Tasks: autostart

[Run]
Filename: "{app}\LTAKey.exe"; Parameters: "--setup-ime"; StatusMsg: "Đang cài IME, hãy đồng ý khi Windows hỏi..."; Tasks: ime
Filename: "{app}\LTAKey.exe"; Description: "{cm:LaunchProgram,LTAKey}"; Flags: nowait postinstall skipifsilent

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ImeKey = 'SOFTWARE\Classes\CLSID\{6E0B2C1F-3D5A-4B7E-9C64-51A8D2F0E7B3}';
  Mutex = 'LTAKey.SingleInstance';

// Đóng LTAKey đang chạy. False nếu không đóng được, vd. nó đang có quyền admin.
function CloseLTAKey: Boolean;
var
  I: Integer;
begin
  if CheckForMutexes(Mutex) then
    PostMessage(FindWindowByClassName('LTAKeyWindow'), $0010, 0, 0);
  I := 0;
  while CheckForMutexes(Mutex) and (I < 50) do begin
    Sleep(100);
    I := I + 1;
  end;
  Result := not CheckForMutexes(Mutex);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if not CloseLTAKey then
    Result := 'Không đóng được LTAKey đang chạy. Hãy thoát LTAKey từ biểu tượng khay rồi cài lại.';
end;

function InitializeUninstall: Boolean;
begin
  Result := True;
  while Result and not CloseLTAKey do
    Result := SuppressibleMsgBox('Hãy thoát LTAKey từ biểu tượng khay rồi bấm OK.', mbError, MB_OKCANCEL, IDCANCEL) = IDOK;
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Value: String;
  Code: Integer;
begin
  if Step = usUninstall then begin
    if RegQueryStringValue(HKCU, RunKey, 'LTAKey', Value) and
       (Pos(Lowercase('"' + ExpandConstant('{app}\LTAKey.exe') + '"'), Lowercase(Value)) = 1) then
      RegDeleteValue(HKCU, RunKey, 'LTAKey');
    if UninstallSilent then exit;
    if RegKeyExists(HKLM64, ImeKey) and
       (MsgBox('Gỡ luôn IME LTAKey khỏi Windows? Windows sẽ hỏi quyền admin.', mbConfirmation, MB_YESNO) = IDYES) then
      Exec(ExpandConstant('{app}\LTAKey.exe'), '--remove-ime', '', SW_SHOW, ewWaitUntilTerminated, Code);
    if MsgBox('Xoá luôn cài đặt, bảng gõ tắt và từ riêng của bạn?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then begin
      DeleteFile(ExpandConstant('{app}\settings.ini'));
      DeleteFile(ExpandConstant('{app}\macro.txt'));
      DeleteFile(ExpandConstant('{app}\apps.txt'));
      DeleteFile(ExpandConstant('{app}\keymap.txt'));
      DeleteFile(ExpandConstant('{app}\chinhta.txt'));
    end;
  end;
  if Step = usPostUninstall then
    RemoveDir(ExpandConstant('{app}'));   // chỉ xoá khi thư mục đã trống
end;
