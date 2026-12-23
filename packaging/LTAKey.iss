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
; Chỉ có một trang chọn (trang việc làm thêm), ô nơi cài được đưa sang đó, xem InitializeWizard
DisableDirPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=..\app\LTAKey.ico
UninstallDisplayIcon={app}\LTAKey.exe
; Theo nền sáng/tối của Windows
WizardStyle=modern dynamic windows11 hidebevels
WizardBackColor=#ffffff
WizardBackColorDynamicDark=#202020
WizardImageFile=trinh-cai.png
WizardImageFileDynamicDark=trinh-cai.png
WizardSmallImageFile=
WizardSmallImageFileDynamicDark=
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
OutputBaseFilename=LTAKey-{#Version}-setup

[Languages]
Name: "vi"; MessagesFile: "compiler:Default.isl,TiengViet.isl"

[Tasks]
Name: "autostart"; Description: "Khởi động cùng Windows"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: "ime"; Description: "Dùng cơ chế IME của Windows (cần quyền admin)"; Flags: unchecked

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
; LTAKey tự gọi trình cài đặt này khi cập nhật, xong thì mở lại
Filename: "{app}\LTAKey.exe"; Flags: nowait; Check: Relaunching

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ImeKey = 'SOFTWARE\Classes\CLSID\{6E0B2C1F-3D5A-4B7E-9C64-51A8D2F0E7B3}';
  Mutex = 'LTAKey.SingleInstance';

// Đóng LTAKey đang chạy. Nó chạy với quyền admin thì có thể không nhận lệnh đóng của trình cài đặt,
// khi đó nhờ Exe, một LTAKey.exe khác, đóng với quyền admin (Windows sẽ hỏi).
function CloseLTAKey(Exe: String): Boolean;
var
  I, Code: Integer;
begin
  if CheckForMutexes(Mutex) then
    PostMessage(FindWindowByClassName('LTAKeyWindow'), $0010, 0, 0);
  I := 0;
  while CheckForMutexes(Mutex) and (I < 50) do begin
    Sleep(100);
    I := I + 1;
    if (I = 15) and (Exe <> '') then
      ShellExec('runas', Exe, '--quit', '', SW_SHOWNORMAL, ewWaitUntilTerminated, Code);
  end;
  Result := not CheckForMutexes(Mutex);
end;

procedure ShowLicense(Sender: TObject; const Link: string; LinkType: TSysLinkType);
var
  Code: Integer;
begin
  ExtractTemporaryFile('LICENSE.txt');
  ShellExec('open', ExpandConstant('{tmp}\LICENSE.txt'), '', '', SW_SHOWNORMAL, ewNoWait, Code);
end;

// Hình ở cạnh trái của mọi trang, và một trang duy nhất để chọn
procedure InitializeWizard;
var
  Gap: Integer;
  DirLabel: TNewStaticText;
  License: TNewLinkLabel;
begin
  with WizardForm do begin
    Gap := ClientHeight * 538 div 1152;   // tỉ lệ của trinh-cai.png
    WizardBitmapImage.Parent := WizardForm;
    WizardBitmapImage.Stretch := True;
    WizardBitmapImage.SetBounds(0, 0, Gap, ClientHeight);
    OuterNotebook.Left := Gap;
    OuterNotebook.Width := ClientWidth - Gap;
    MainPanel.Width := InnerPage.ClientWidth;
    InnerNotebook.Left := ScaleX(24);
    InnerNotebook.Width := InnerPage.ClientWidth - ScaleX(48);
    PageNameLabel.Left := ScaleX(24);
    PageNameLabel.Top := ScaleY(20);
    PageNameLabel.Width := MainPanel.Width - ScaleX(48);
    PageNameLabel.Font.Size := 15;
    PageNameLabel.Height := ScaleY(30);
    PageDescriptionLabel.Left := PageNameLabel.Left;
    PageDescriptionLabel.Top := PageNameLabel.Top + ScaleY(32);
    PageDescriptionLabel.Width := PageNameLabel.Width;
    MainPanel.Height := PageDescriptionLabel.Top + ScaleY(24);
    InnerNotebook.Height := InnerNotebook.Top + InnerNotebook.Height - MainPanel.Height - ScaleY(12);
    InnerNotebook.Top := MainPanel.Height + ScaleY(12);

    SelectTasksLabel.Visible := False;
    DirLabel := TNewStaticText.Create(WizardForm);
    DirLabel.Parent := SelectTasksPage;
    DirLabel.Caption := 'Nơi cài';
    DirBrowseButton.Parent := SelectTasksPage;
    DirBrowseButton.Caption := 'Đổi...';
    DirBrowseButton.Width := ScaleX(72);
    DirBrowseButton.Left := SelectTasksPage.ClientWidth - DirBrowseButton.Width;
    DirBrowseButton.Top := DirLabel.Height + ScaleY(6);
    // Chỉ đổi bằng nút để đường dẫn luôn hợp lệ
    DirEdit.Parent := SelectTasksPage;
    DirEdit.ReadOnly := True;
    DirEdit.Left := 0;
    DirEdit.Width := DirBrowseButton.Left - ScaleX(8);
    DirEdit.Top := DirBrowseButton.Top + (DirBrowseButton.Height - DirEdit.Height) div 2;

    License := TNewLinkLabel.Create(WizardForm);
    License.Parent := SelectTasksPage;
    License.Caption := 'Phần mềm tự do, theo <a id="gpl">giấy phép GPL</a>.';
    License.AdjustHeight;
    License.Top := SelectTasksPage.ClientHeight - License.Height - ScaleY(8);
    License.Anchors := [akLeft, akBottom];
    License.OnLinkClick := @ShowLicense;

    TasksList.Left := 0;
    TasksList.Width := SelectTasksPage.ClientWidth;
    TasksList.Top := DirBrowseButton.Top + DirBrowseButton.Height + ScaleY(18);
    TasksList.Height := License.Top - TasksList.Top - ScaleY(8);
    TasksList.MinItemHeight := ScaleY(30);

    WizardBitmapImage2.Visible := False;
    FinishedHeadingLabel.Left := ScaleX(24);
    FinishedHeadingLabel.Width := FinishedPage.ClientWidth - ScaleX(48);
    FinishedHeadingLabel.Font.Size := 15;
    FinishedLabel.Left := FinishedHeadingLabel.Left;
    FinishedLabel.Width := FinishedHeadingLabel.Width;
    RunList.Left := FinishedHeadingLabel.Left;
    RunList.Width := FinishedHeadingLabel.Width;
  end;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  WizardForm.BackButton.Visible := CurPageID = wpPreparing;   // không đóng được LTAKey thì quay lại thử lần nữa
  if CurPageID = wpSelectTasks then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall)
  else if CurPageID = wpFinished then
    WizardForm.NextButton.Left := WizardForm.CancelButton.Left;   // nút Huỷ đã ẩn
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Exe: String;
begin
  Exe := '';
  if CheckForMutexes(Mutex) and not WizardSilent then begin
    ExtractTemporaryFile('LTAKey.exe');
    Exe := ExpandConstant('{tmp}\LTAKey.exe');
  end;
  if not CloseLTAKey(Exe) then
    Result := 'Chưa đóng được LTAKey đang chạy. Hãy bấm Quay lại để thử lần nữa, hoặc thoát LTAKey từ biểu tượng khay trước.';
end;

function Relaunching: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/RELAUNCH') = 0 then
      Result := WizardSilent;
end;

function InitializeUninstall: Boolean;
var
  Exe: String;
begin
  Result := True;
  Exe := '';
  if not UninstallSilent then
    Exe := ExpandConstant('{app}\LTAKey.exe');
  while Result and not CloseLTAKey(Exe) do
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
      DeleteFile(ExpandConstant('{app}\ai.ini'));
      DeleteFile(ExpandConstant('{app}\macro.txt'));
      DeleteFile(ExpandConstant('{app}\apps.txt'));
      DeleteFile(ExpandConstant('{app}\keymap.txt'));
      DeleteFile(ExpandConstant('{app}\chinhta.txt'));
    end;
  end;
  if Step = usPostUninstall then
    RemoveDir(ExpandConstant('{app}'));   // chỉ xoá khi thư mục đã trống
end;
