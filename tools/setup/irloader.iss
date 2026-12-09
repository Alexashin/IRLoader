; Движок установки IRLoader 2 (Inno Setup 6.6+): копирует файлы и удаляет их. Пользователь видит окно
; tools/installer, которое запускает его тихо; своё окно у движка только при удалении. Сборка: tools\make_setup.ps1.
#define AppName "IRLoader 2"
#define BinName "GuitarImpulseLoader 2"
#define Publisher "Studio600ru"
#define Copyright "Copyright (C) 2026 Studio600ru"
#define SiteUrl "https://github.com/Alexashin/IRLoader"
#define ContactEmail "600rub@mail.ru"
#ifndef AppVersion
  #error AppVersion не задан
#endif
#ifndef SourceDir
  #error SourceDir не задан
#endif

[Setup]
AppId={{FC79CFC9-C010-49AE-BF09-E37894D940C3}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#Publisher}
AppPublisherURL={#SiteUrl}
AppSupportURL={#SiteUrl}
AppUpdatesURL={#SiteUrl}/releases
AppContact={#ContactEmail}
AppCopyright={#Copyright}
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#Publisher}
VersionInfoDescription={#AppName} Setup
VersionInfoCopyright={#Copyright}
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}
DefaultDirName={localappdata}\Programs\{#AppName}
PrivilegesRequired=lowest
OutputDir={#OutDir}
OutputBaseFilename=IRLoader-2-Engine
Compression=lzma2
SolidCompression=yes
; Окно удаления в той же графитовой палитре
WizardStyle=modern dark includetitlebar
WizardBackColor=#121620
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#BinName}.exe
SetupIconFile={#SourcePath}\..\..\assets\icon.ico
#ifdef Sign
SignTool=irloader
SignedUninstaller=yes
#endif
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
; JUCE 8: Windows 10 и новее
MinVersion=10.0.14393

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktop"; Description: "Ярлык IRLoader 2 на рабочем столе"; GroupDescription: "Дополнительно:"
Name: "startmenu"; Description: "Папка IRLoader 2 в меню «Пуск»"; GroupDescription: "Дополнительно:"

[InstallDelete]
; в ранней сборке 2.1.1 инструкция была текстовой
Type: files; Name: "{app}\Инструкция.txt"

[Files]
Source: "{#SourceDir}\{#BinName}.vst3\*"; DestDir: "{localappdata}\Programs\Common\VST3\{#BinName}.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#SourceDir}\{#BinName}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\Инструкция.pdf"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion

[InstallDelete]
; Повторная установка со снятой галочкой убирает прежние ярлыки
Type: files; Name: "{autodesktop}\{#AppName}.lnk"
Type: filesandordirs; Name: "{autoprograms}\{#AppName}"

[Icons]
Name: "{autoprograms}\{#AppName}\{#AppName}"; Filename: "{app}\{#BinName}.exe"; Tasks: startmenu
Name: "{autoprograms}\{#AppName}\Инструкция"; Filename: "{app}\Инструкция.pdf"; Tasks: startmenu
Name: "{autoprograms}\{#AppName}\Удалить {#AppName}"; Filename: "{uninstallexe}"; Tasks: startmenu
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#BinName}.exe"; Tasks: desktop

[UninstallDelete]
Type: filesandordirs; Name: "{localappdata}\Programs\Common\VST3\{#BinName}.vst3"

[Code]
// Загруженный exe или модуль плагина нельзя открыть на запись
function InUse(const Path: String): Boolean;
var Stream: TFileStream;
begin
  Result := False;
  if not FileExists(Path) then
    Exit;
  try
    Stream := TFileStream.Create(Path, fmOpenReadWrite or fmShareExclusive);
    Stream.Free();
  except
    Result := True;
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := not InUse(ExpandConstant('{app}\{#BinName}.exe'))
            and not InUse(ExpandConstant('{localappdata}\Programs\Common\VST3\{#BinName}.vst3\Contents\x86_64-win\{#BinName}.vst3'));
  if not Result then
    SuppressibleMsgBox('IRLoader 2 сейчас открыт. Закройте DAW и IRLoader 2 и запустите удаление снова.',
                       mbError, MB_OK, IDOK);
end;

// Настройки удаляются только по галочке. Тихое удаление: ключ /PURGE
function AskPurge(): Boolean;
var
  Form: TSetupForm;
  Info: TNewStaticText;
  Purge: TNewCheckBox;
  Ok: TNewButton;
  i: Integer;
begin
  Result := False;
  for i := 1 to ParamCount do
    if CompareText(ParamStr(i), '/PURGE') = 0 then
      Result := True;
  if UninstallSilent then
    Exit;

  Form := CreateCustomForm(430, 160, True, False);
  try
    Form.Caption := 'Удаление IRLoader 2';
    Info := TNewStaticText.Create(Form);
    Info.Parent := Form;
    Info.SetBounds(ScaleX(16), ScaleY(16), ScaleX(398), ScaleY(40));
    Info.AutoSize := False;
    Info.WordWrap := True;
    Info.Caption := 'Программа и плагин будут удалены. Ваши пресеты и файлы импульсов останутся.';

    Purge := TNewCheckBox.Create(Form);
    Purge.Parent := Form;
    Purge.SetBounds(ScaleX(16), ScaleY(68), ScaleX(398), ScaleY(22));
    Purge.Caption := 'Удалить также настройки (папка IR, недавние файлы)';

    Ok := TNewButton.Create(Form);
    Ok.Parent := Form;
    Ok.SetBounds(ScaleX(314), ScaleY(120), ScaleX(100), ScaleY(26));
    Ok.Caption := 'Продолжить';
    Ok.ModalResult := mrOk;
    Ok.Default := True;

    // Закрытие крестиком: настройки сохраняются
    if Form.ShowModal() = mrOk then
      Result := Purge.Checked;
  finally
    Form.Free();
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if (CurUninstallStep = usUninstall) and AskPurge() then
  begin
    // Плагин и отдельное приложение хранят настройки в разных файлах
    DeleteFile(ExpandConstant('{userappdata}\studio600\IRLoader 2.settings'));
    RemoveDir(ExpandConstant('{userappdata}\studio600'));
    DeleteFile(ExpandConstant('{userappdata}\IRLoader 2.settings'));
  end;
end;
