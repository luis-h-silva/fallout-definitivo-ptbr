; Fallout: Versão Definitiva PT-BR
; Compilar com o Inno Setup 6.7 ou mais novo: ISCC.exe fallout-ptbr.iss
; Segue as mesmas regras do instalador.ps1 e usa a mesma pasta _backup-ptbr,
; então um pode atualizar ou remover o que o outro instalou.

#ifndef Pacote
  #define Pacote "..\saida\pacote"
#endif
#define Versao "1.0.2"
#define Nome "Fallout: Versão Definitiva PT-BR"
#define Docs "Versao Definitiva PT-BR"

[Setup]
AppId={{6E0B7B0E-2C1D-4E57-9A53-8D1F0F1A97BE}
AppName={#Nome}
AppVersion={#Versao}
AppVerName={#Nome} {#Versao}
AppPublisher=luis-h-silva
AppPublisherURL=https://github.com/luis-h-silva
VersionInfoVersion={#Versao}
VersionInfoDescription=Instalador do mod {#Nome}
VersionInfoCompany=luis-h-silva
VersionInfoProductName={#Nome}
VersionInfoProductVersion={#Versao}
VersionInfoCopyright=Mod gratuito e não comercial. Fallout pertence à Bethesda Softworks.
AppCopyright=Mod gratuito e não comercial. Fallout pertence à Bethesda Softworks.
AppComments=Mod em português do Brasil para o Fallout 1. Créditos e licenças na pasta Versao Definitiva PT-BR.
DefaultDirName={code:PastaInicial}
AppendDefaultDirName=no
DirExistsWarning=no
UsePreviousAppDir=yes
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
AppMutex=FalloutVersaoDefinitivaPTBR,InterplayGenericAutorunMutex
MinVersion=6.1sp1
UninstallFilesDir={app}\{#Docs}
UninstallDisplayIcon={app}\fallout-ptbr.exe
UninstallDisplayName={#Nome}
OutputBaseFilename=Fallout-Versao-Definitiva-PT-BR-{#Versao}-Instalador
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
WizardImageFile=grande1.bmp,grande2.bmp
WizardSmallImageFile=pequena55.bmp,pequena110.bmp
SetupIconFile=icone.ico
InfoBeforeFile=antes.txt
ShowLanguageDialog=no

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Messages]
WelcomeLabel1=Fallout: Versão Definitiva PT-BR
FinishedHeadingLabel=Pronto!
ClickFinish=Clique em Concluir para sair.
WelcomeLabel2=Este programa vai instalar o mod [name/ver] no seu Fallout 1.%n%nÉ preciso ter o jogo instalado. Feche o Fallout antes de continuar.
ClickNext=Clique em Avançar para continuar ou em Cancelar para sair.
WizardInfoBefore=Antes de instalar
InfoBeforeLabel=O que o mod faz e de quem ele é.
InfoBeforeClickLabel=Quando estiver pronto, clique em Avançar.
WizardSelectDir=Pasta do jogo
SelectDirDesc=Onde está o seu Fallout 1?
WizardSelectTasks=Atalho
SelectTasksDesc=Quer um atalho para abrir o jogo direto?
SelectTasksLabel2=Marque se quiser e clique em Avançar.
WizardReady=Tudo pronto
ReadyLabel1=O mod está pronto para ser instalado.
ReadyLabel2a=Clique em Instalar para continuar ou em Voltar para mudar alguma coisa.
InstallingLabel=Aguarde enquanto o mod é instalado e os arquivos originais são guardados.
SelectDirLabel3=O mod será instalado na pasta do Fallout 1.
SelectDirBrowseLabel=Confira se é a pasta certa, a que tem o arquivo MASTER.DAT, e clique em Avançar.
FinishedLabel=O mod foi instalado. Abra o Fallout pela Steam e clique em Jogar.%n%nOs ajustes do mod ficam dentro do jogo, em OPÇÕES.
FinishedLabelNoIcons=O mod foi instalado. Abra o Fallout pela Steam e clique em Jogar.%n%nOs ajustes do mod ficam dentro do jogo, em OPÇÕES.
ConfirmUninstall=Remover o %1 e devolver os arquivos originais do jogo?%n%nSeus jogos salvos não serão apagados.

[Tasks]
Name: "atalho"; Description: "Criar um atalho na área de trabalho, sem passar pelo launcher"; Flags: unchecked

[Files]
; A remoção destes é feita pelo código, a partir da lista em _backup-ptbr.
Source: "{#Pacote}\arquivos\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall; BeforeInstall: GuardarOriginal
; O botão Jogar do launcher abre o falloutwHR.exe. O launcher não é alterado.
Source: "{#Pacote}\arquivos\fallout-ptbr.exe"; DestDir: "{app}"; DestName: "falloutwHR.exe"; Flags: ignoreversion uninsneveruninstall; Check: TemJogoHR; BeforeInstall: GuardarOriginal
Source: "{#Pacote}\LEIA-ME.txt"; DestDir: "{app}\{#Docs}"; Flags: ignoreversion
Source: "{#Pacote}\CREDITOS.txt"; DestDir: "{app}\{#Docs}"; Flags: ignoreversion
Source: "{#Pacote}\licencas\*"; DestDir: "{app}\{#Docs}\licencas"; Flags: ignoreversion

[Icons]
Name: "{autodesktop}\Fallout PT-BR"; Filename: "{app}\fallout-ptbr.exe"; WorkingDir: "{app}"; Tasks: atalho

[Run]
Filename: "{app}\{#Docs}\LEIA-ME.txt"; Description: "Ler o LEIA-ME"; Flags: postinstall shellexec skipifsilent unchecked
Filename: "{app}\fallout-ptbr.exe"; Description: "Abrir o jogo agora"; WorkingDir: "{app}"; Flags: postinstall nowait skipifsilent unchecked

[Code]
var
  Anteriores: TStringList; { o que uma instalação anterior do mod colocou }
  Novos: TStringList;      { o que esta versão coloca }
  Incompleta: Boolean;     { começou a copiar e não terminou }

function SetFileAttributes(lpFileName: String; dwFileAttributes: DWORD): BOOL;
external 'SetFileAttributesW@kernel32.dll stdcall';

function Barra(const S: String): String;
begin
  Result := AddBackslash(S);
end;

{ Fallout 2 também tem MASTER.DAT e CRITTER.DAT. }
function EhFallout1(const Pasta: String): Boolean;
begin
  Result := (Pasta <> '')
    and FileExists(Barra(Pasta) + 'MASTER.DAT')
    and FileExists(Barra(Pasta) + 'CRITTER.DAT')
    and not FileExists(Barra(Pasta) + 'fallout2.exe')
    and not FileExists(Barra(Pasta) + 'fallout2HR.exe');
end;

function NaBiblioteca(const Steam: String): String;
var
  Linhas: TArrayOfString;
  I, P: Integer;
  S: String;
begin
  Result := Barra(Steam) + 'steamapps\common\Fallout';
  if EhFallout1(Result) then Exit;

  if LoadStringsFromFile(Barra(Steam) + 'steamapps\libraryfolders.vdf', Linhas) then
    for I := 0 to GetArrayLength(Linhas) - 1 do
    begin
      S := Trim(Linhas[I]);
      if Pos('"path"', S) = 1 then
      begin
        Delete(S, 1, Length('"path"'));
        P := Pos('"', S);
        Delete(S, 1, P);
        P := Pos('"', S);
        S := Copy(S, 1, P - 1);
        StringChangeEx(S, '\\', '\', True);
        Result := Barra(S) + 'steamapps\common\Fallout';
        if EhFallout1(Result) then Exit;
      end;
    end;
  Result := '';
end;

function NaGog(): String;
var
  Jogos: TArrayOfString;
  I: Integer;
begin
  if RegGetSubkeyNames(HKLM32, 'SOFTWARE\GOG.com\Games', Jogos) then
    for I := 0 to GetArrayLength(Jogos) - 1 do
      if RegQueryStringValue(HKLM32, 'SOFTWARE\GOG.com\Games\' + Jogos[I], 'path', Result) and EhFallout1(Result) then
        Exit;
  Result := 'C:\GOG Games\Fallout';
  if EhFallout1(Result) then Exit;
  Result := ExpandConstant('{commonpf32}\GOG Galaxy\Games\Fallout');
  if EhFallout1(Result) then Exit;
  Result := '';
end;

function PastaInicial(Param: String): String;
var
  Steam: String;
begin
  Result := ExpandConstant('{src}');
  if EhFallout1(Result) then Exit;

  if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', Steam) then
  begin
    StringChangeEx(Steam, '/', '\', True);
    Result := NaBiblioteca(Steam);
    if Result <> '' then Exit;
  end;
  if RegQueryStringValue(HKLM32, 'SOFTWARE\Valve\Steam', 'InstallPath', Steam) then
  begin
    Result := NaBiblioteca(Steam);
    if Result <> '' then Exit;
  end;

  Result := NaGog();
  if Result = '' then
    Result := 'C:\';
end;

function PodeGravar(const Pasta: String): Boolean;
var
  Teste: String;
begin
  Teste := Barra(Pasta) + '~ptbr.tmp';
  Result := SaveStringToFile(Teste, 'x', False);
  DeleteFile(Teste);
end;

function MotivoPasta(const Pasta: String): String;
begin
  Result := '';
  if not EhFallout1(Pasta) then
    Result := 'Não encontrei o Fallout 1 nesta pasta.' + #13#10#13#10
      + 'Escolha a pasta que tem os arquivos MASTER.DAT e CRITTER.DAT.' + #13#10
      + 'Na Steam: botão direito no jogo, Gerenciar, Ver arquivos locais.'
  else if not PodeGravar(Pasta) then
    Result := 'O Windows não deixa gravar nesta pasta.' + #13#10#13#10
      + 'Feche este instalador, clique nele com o botão direito e escolha Executar como administrador.';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Motivo: String;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    Motivo := MotivoPasta(WizardDirValue);
    if Motivo <> '' then
    begin
      SuppressibleMsgBox(Motivo, mbError, MB_OK, IDOK);
      Result := False;
    end;
  end;
end;

{ Instalação silenciosa não passa pela tela da pasta. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := MotivoPasta(WizardDirValue);
end;

function TemJogoHR(): Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\falloutwHR.exe'));
end;

function Copias(): String;
begin
  Result := ExpandConstant('{app}\_backup-ptbr\');
end;

procedure CarregarLista(Lista: TStringList; const Arquivo: String);
var
  Linhas: TArrayOfString;
  I: Integer;
begin
  Lista.CaseSensitive := False;
  if LoadStringsFromFile(Arquivo, Linhas) then
    for I := 0 to GetArrayLength(Linhas) - 1 do
      if (Trim(Linhas[I]) <> '') and (Lista.IndexOf(Linhas[I]) < 0) then
        Lista.Add(Linhas[I]);
end;

{ Cópias antigas do jogo podem ter arquivos marcados como somente leitura. }
procedure Liberar(const Arquivo: String);
begin
  if FileExists(Arquivo) then
    SetFileAttributes(Arquivo, FILE_ATTRIBUTE_NORMAL);
end;

procedure Guardar(const Rel: String);
var
  Atual, Copia: String;
begin
  Atual := ExpandConstant('{app}\') + Rel;
  Copia := Copias() + 'originais\' + Rel;
  if FileExists(Atual) and not FileExists(Copia) and (Anteriores.IndexOf(Rel) < 0) then
  begin
    ForceDirectories(ExtractFileDir(Copia));
    if not CopyFile(Atual, Copia, True) then
      RaiseException('Não consegui guardar uma cópia de ' + Rel + '. Nada mais foi alterado.');
  end;
end;

{ Roda antes de cada arquivo ser gravado. }
procedure GuardarOriginal();
var
  Rel: String;
begin
  Rel := ExpandConstant(CurrentFileName);
  if CompareText(ExtractFileName(Rel), 'falloutwHR.exe') = 0 then
    Rel := 'falloutwHR.exe'
  else
    Delete(Rel, 1, Length(ExpandConstant('{app}\')));

  Guardar(Rel);
  Liberar(ExpandConstant('{app}\') + Rel);
  if Novos.IndexOf(Rel) < 0 then
    Novos.Add(Rel);
  { A lista vai para o disco antes do arquivo, para dar para desfazer até uma instalação interrompida. }
  if Anteriores.IndexOf(Rel) < 0 then
    SaveStringToFile(Copias() + 'instalados.txt', Rel + #13#10, True);
end;

procedure Ajustar(var T: AnsiString; const Chave, Valor, Secao: String; const SoSeFor: String);
var
  S, Resto: AnsiString;
  P, F: Integer;
begin
  S := #10 + T;
  P := Pos(AnsiString(#10 + Chave + '='), S);
  if P > 0 then
  begin
    Resto := Copy(S, P + 1 + Length(Chave) + 1, Length(S));
    F := 1;
    while (F <= Length(Resto)) and (Resto[F] <> #13) and (Resto[F] <> #10) do
      F := F + 1;
    if (SoSeFor <> '') and (Copy(Resto, 1, F - 1) <> AnsiString(SoSeFor)) then
      Exit;
    S := Copy(S, 1, P) + AnsiString(Chave + '=' + Valor) + Copy(Resto, F, Length(Resto));
  end
  else if SoSeFor = '' then
  begin
    P := Pos(AnsiString('[' + Secao + ']'), S);
    if P = 0 then
      S := S + AnsiString(#13#10 + '[' + Secao + ']' + #13#10 + Chave + '=' + Valor + #13#10)
    else
    begin
      P := P + Length(Secao) + 2;
      S := Copy(S, 1, P - 1) + AnsiString(#13#10 + Chave + '=' + Valor) + Copy(S, P, Length(S));
    end;
  end;
  T := Copy(S, 2, Length(S));
end;

procedure AjustarConfiguracao();
var
  Arquivo: String;
  T: AnsiString;
begin
  Guardar('fallout.cfg');
  Arquivo := ExpandConstant('{app}\fallout.cfg');
  if not LoadStringFromFile(Arquivo, T) then
    T := '[preferences]'#13#10'subtitles=0'#13#10'running=0'#13#10#13#10
      + '[system]'#13#10'critter_dat=critter.dat'#13#10'critter_patches=data'#13#10'language=english'#13#10
      + 'master_dat=master.dat'#13#10'master_patches=data'#13#10#13#10
      + '[sound]'#13#10'music_path1=data\sound\music\'#13#10'music_path2=data\sound\music\'#13#10;
  Ajustar(T, 'language', 'portuguese', 'system', '');
  Ajustar(T, 'subtitles', '1', 'preferences', '');
  Ajustar(T, 'running', '1', 'preferences', '');
  { O volume de fábrica é baixo. Só mexe se ninguém mexeu ainda. }
  Ajustar(T, 'master_volume', '28000', 'sound', '22281');
  Ajustar(T, 'music_volume', '26000', 'sound', '22281');
  Ajustar(T, 'sndfx_volume', '26000', 'sound', '22281');
  Ajustar(T, 'speech_volume', '26000', 'sound', '22281');
  Liberar(Arquivo);
  if not SaveStringToFile(Arquivo, T, False) then
    SuppressibleMsgBox('Não consegui gravar o fallout.cfg. O jogo vai abrir em inglês.' + #13#10
      + 'Confira se o arquivo não está aberto em outro programa e instale de novo.', mbError, MB_OK, IDOK);
end;

{ O que a versão anterior colocou e esta não usa volta ao original. }
procedure DevolverSobras();
var
  I: Integer;
  Rel, Alvo, Copia: String;
  Texto: TArrayOfString;
begin
  for I := 0 to Anteriores.Count - 1 do
  begin
    Rel := Anteriores[I];
    if (Novos.IndexOf(Rel) >= 0) or (CompareText(Rel, 'fallout-ptbr.ini') = 0) then
      Continue;
    Alvo := ExpandConstant('{app}\') + Rel;
    Copia := Copias() + 'originais\' + Rel;
    if FileExists(Copia) then
    begin
      Liberar(Alvo);
      CopyFile(Copia, Alvo, False);
      Liberar(Copia);
      DeleteFile(Copia);
    end
    else
      DeleteFile(Alvo);
  end;

  SetArrayLength(Texto, Novos.Count);
  for I := 0 to Novos.Count - 1 do
    Texto[I] := Novos[I];
  SaveStringsToFile(Copias() + 'instalados.txt', Texto, False);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
  begin
    Anteriores := TStringList.Create;
    Novos := TStringList.Create;
    Novos.CaseSensitive := False;
    CarregarLista(Anteriores, Copias() + 'instalados.txt');
    ForceDirectories(Copias() + 'originais');
    Incompleta := Anteriores.Count = 0;
  end
  else if CurStep = ssPostInstall then
  begin
    AjustarConfiguracao();
    DevolverSobras();
    Incompleta := False;
  end;
end;

procedure Restaurar(const Origem, Destino: String);
var
  R: TFindRec;
begin
  if FindFirst(Origem + '*', R) then
  try
    repeat
      if (R.Name <> '.') and (R.Name <> '..') then
        if R.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then
          Restaurar(Origem + R.Name + '\', Destino + R.Name + '\')
        else
        begin
          ForceDirectories(Destino);
          Liberar(Destino + R.Name);
          CopyFile(Origem + R.Name, Destino + R.Name, False);
        end;
    until not FindNext(R);
  finally
    FindClose(R);
  end;
end;

procedure Desfazer();
var
  Lista: TStringList;
  I: Integer;
  Jogo, Pasta: String;
begin
  Lista := TStringList.Create;
  CarregarLista(Lista, Copias() + 'instalados.txt');
  { Sem a lista (já removido pelo DESINSTALAR.bat) não há nada para desfazer. }
  if Lista.Count = 0 then Exit;

  Jogo := ExpandConstant('{app}\');
  for I := 0 to Lista.Count - 1 do
    DeleteFile(Jogo + Lista[I]);
  DeleteFile(Jogo + 'fallout-ptbr.ini');
  DeleteFile(Jogo + 'falha-ptbr.txt');
  DeleteFile(Jogo + 'registro-ptbr.txt');

  Restaurar(Copias() + 'originais\', Jogo);

  { Pastas que o mod criou e ficaram vazias. RemoveDir não apaga pasta com arquivos. }
  for I := 0 to Lista.Count - 1 do
  begin
    Pasta := ExtractFileDir(Lista[I]);
    while Pasta <> '' do
    begin
      RemoveDir(Jogo + Pasta);
      Pasta := ExtractFileDir(Pasta);
    end;
  end;

  DelTree(ExpandConstant('{app}\_backup-ptbr'), True, True, True);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    Desfazer();
end;

{ Primeira instalação cancelada no meio: a pasta volta a ser como era. }
procedure DeinitializeSetup();
begin
  if Incompleta then
    Desfazer();
end;
