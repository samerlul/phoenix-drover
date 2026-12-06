Unicode true
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"
!cd ".."
Name "Drover for Phoenix"
OutFile "dist\DroverPhoenix-Setup-0.1.2-x64.exe"
InstallDir "$LOCALAPPDATA\DroverPhoenix"
InstallDirRegKey HKCU "Software\DroverPhoenix" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ShowInstDetails show
VIProductVersion "0.1.2.0"
VIAddVersionKey /LANG=1033 "ProductName" "Drover for Phoenix"
VIAddVersionKey /LANG=1033 "FileDescription" "Drover for Phoenix Setup"
VIAddVersionKey /LANG=1033 "FileVersion" "0.1.2"
VIAddVersionKey /LANG=1033 "LegalCopyright" "2026 Drover for Phoenix contributors"

Var PhoenixFolder
Var SunbirdMode
Var Dialog
Var FolderControl
Var SunbirdControl
Var Parameters
Var AutoPhoenix
Var AutoControl
Var BrowseControl

!insertmacro MUI_PAGE_WELCOME
Page custom ConfigurePage ConfigureLeave
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\DroverPhoenix.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open Phoenix with Drover"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
 SetShellVarContext current
 SetRegView 64
 ${IfNot} ${RunningX64}
  MessageBox MB_OK|MB_ICONSTOP "This release requires Windows x64."
  SetErrorLevel 2
  Abort
 ${EndIf}
 StrCpy $PhoenixFolder "$LOCALAPPDATA\DiscordPhoenix\app"
 StrCpy $SunbirdMode "1"
 StrCpy $AutoPhoenix "1"
 ${GetParameters} $Parameters
 ${GetOptions} $Parameters "/PHOENIX=" $0
 ${If} $0 != ""
  StrCpy $PhoenixFolder $0
  StrCpy $AutoPhoenix "0"
 ${EndIf}
 ${GetOptions} $Parameters "/SUNBIRD=" $0
 ${If} $0 != ""
  StrCpy $SunbirdMode $0
 ${EndIf}
 InitPluginsDir
 SetOutPath "$PLUGINSDIR"
 File /oname=validate.exe "build\DroverPhoenix.exe"
FunctionEnd

Function ConfigurePage
 !insertmacro MUI_HEADER_TEXT "Connect to Discord Phoenix" "Choose the native Phoenix client you want to launch."
 nsDialogs::Create 1018
 Pop $Dialog
 ${If} $Dialog == error
  Abort
 ${EndIf}
 ${NSD_CreateCheckbox} 0 0 100% 18u "Download and install compatible Phoenix if needed"
 Pop $AutoControl
 ${If} $AutoPhoenix == "1"
  ${NSD_Check} $AutoControl
 ${EndIf}
 ${NSD_OnClick} $AutoControl AutoChanged
 ${NSD_CreateLabel} 0 23u 100% 20u "Automatic setup needs internet (about 261 MB). Existing Phoenix is kept."
 Pop $0
 ${NSD_CreateDirRequest} 0 48u 79% 14u "$PhoenixFolder"
 Pop $FolderControl
 ${NSD_CreateBrowseButton} 81% 48u 19% 14u "Browse..."
 Pop $BrowseControl
 ${NSD_OnClick} $BrowseControl BrowsePhoenix
 ${NSD_CreateCheckbox} 0 72u 100% 16u "Include Sunbird and launch Phoenix through it"
 Pop $SunbirdControl
 ${If} $SunbirdMode == "1"
  ${NSD_Check} $SunbirdControl
 ${EndIf}
 ${NSD_CreateLabel} 0 96u 100% 42u "Sunbird is included. Existing settings are kept. To use your own native Phoenix folder, turn off automatic setup and Sunbird. Regular Discord is not supported."
 Pop $0
 Call AutoChanged
 nsDialogs::Show
FunctionEnd

Function AutoChanged
 ${NSD_GetState} $AutoControl $AutoPhoenix
 ${If} $AutoPhoenix == "1"
  StrCpy $PhoenixFolder "$LOCALAPPDATA\DiscordPhoenix\app"
  ${NSD_SetText} $FolderControl "$PhoenixFolder"
  EnableWindow $FolderControl 0
  EnableWindow $BrowseControl 0
 ${Else}
  EnableWindow $FolderControl 1
  EnableWindow $BrowseControl 1
 ${EndIf}
FunctionEnd

Function BrowsePhoenix
 nsDialogs::SelectFolderDialog "Choose the Discord Phoenix app folder" "$PhoenixFolder"
 Pop $0
 ${If} $0 != error
  StrCpy $PhoenixFolder $0
  ${NSD_SetText} $FolderControl "$PhoenixFolder"
 ${EndIf}
FunctionEnd

Function ConfigureLeave
 ${NSD_GetState} $AutoControl $AutoPhoenix
 ${NSD_GetText} $FolderControl $PhoenixFolder
 ${NSD_GetState} $SunbirdControl $SunbirdMode
 Call ValidateTarget
FunctionEnd

Function ValidateTarget
 ${If} $AutoPhoenix == "1"
  StrCpy $PhoenixFolder "$LOCALAPPDATA\DiscordPhoenix\app"
 ${Else}
 nsExec::ExecToStack '"$PLUGINSDIR\validate.exe" --validate-folder "$PhoenixFolder"'
 Pop $0
 Pop $1
 ${If} $0 != "0"
  IfSilent +2
   MessageBox MB_OK|MB_ICONEXCLAMATION "Choose a Windows x64 Discord Phoenix folder. This folder did not contain a supported native Phoenix executable."
  SetErrorLevel 2
  Abort
 ${EndIf}
 ${EndIf}
 ${If} $SunbirdMode != "0"
  ${If} $SunbirdMode != "1"
   SetErrorLevel 2
   Abort
  ${EndIf}
  GetFullPathName $0 "$PhoenixFolder"
  GetFullPathName $1 "$LOCALAPPDATA\DiscordPhoenix\app"
  ${If} $0 != $1
   IfSilent +2
    MessageBox MB_OK|MB_ICONEXCLAMATION "Sunbird requires Phoenix in its standard AppData folder. Select that folder or turn off Sunbird integration."
   SetErrorLevel 2
   Abort
  ${EndIf}
 ${EndIf}
FunctionEnd

Section "Install"
 Call ValidateTarget
 IfFileExists "$INSTDIR\DroverPhoenix.exe" 0 new_install
  ExecWait '"$INSTDIR\DroverPhoenix.exe" --stop' $0
  ${If} $0 != "0"
   IfSilent +2
    MessageBox MB_OK|MB_ICONEXCLAMATION "The voice helper is still stopping. Wait a moment and run setup again."
   SetErrorLevel 2
   Abort
  ${EndIf}
  ExecWait '"$INSTDIR\DroverPhoenix.exe" --in-use' $0
  ${If} $0 != "0"
   IfSilent +2
    MessageBox MB_OK|MB_ICONEXCLAMATION "Close Phoenix before updating Drover for Phoenix, then run setup again."
   SetErrorLevel 2
   Abort
  ${EndIf}
 new_install:
 ${If} $AutoPhoenix == "1"
  DetailPrint "Downloading and verifying compatible Phoenix if needed..."
  ExecWait '"$PLUGINSDIR\validate.exe" --ensure-phoenix' $0
  ${If} $0 != "0"
   IfSilent +2
    MessageBox MB_OK|MB_ICONSTOP "Phoenix setup failed. Check your internet connection and try again. An incompatible existing Phoenix installation must be moved or updated separately."
   SetErrorLevel 2
   Abort
  ${EndIf}
  nsExec::ExecToStack '"$PLUGINSDIR\validate.exe" --validate-folder "$PhoenixFolder"'
  Pop $0
  Pop $1
  ${If} $0 != "0"
   SetErrorLevel 2
   Abort
  ${EndIf}
 ${EndIf}
 ${If} $SunbirdMode == "1"
  SetOutPath "$PLUGINSDIR\sunbird"
  File "build\sunbird\sunbird.exe"
  File "build\sunbird\phoenix.dll"
  File "build\sunbird\version.txt"
  File "build\sunbird\LICENSE-Sunbird.txt"
  File "build\sunbird\NOTICE-PhoenixDrover.txt"
  ExecWait '"$PLUGINSDIR\validate.exe" --install-sunbird "$LOCALAPPDATA\Sunbird"' $0
  ${If} $0 != "0"
   IfSilent +2
    MessageBox MB_OK|MB_ICONEXCLAMATION "Sunbird could not be installed without replacing existing files. Your existing files were preserved. Check the Sunbird folder and try again, or turn off Sunbird integration."
   SetErrorLevel 2
   Abort
  ${EndIf}
 ${EndIf}
 SetOutPath "$INSTDIR"
 File "build\DroverPhoenix.exe"
 File "build\PhoenixDroverBridge.dll"
 File "build\drover-packet.bin"
 File "README.md"
 File "LICENSE"
 WriteINIStr "$INSTDIR\settings.ini" "Phoenix" "Folder" "$PhoenixFolder"
 WriteINIStr "$INSTDIR\settings.ini" "Integration" "Sunbird" "$SunbirdMode"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateShortcut "$DESKTOP\Drover for Phoenix.lnk" "$INSTDIR\DroverPhoenix.exe" "" "$PhoenixFolder\Discord.exe"
 CreateShortcut "$SMPROGRAMS\Drover for Phoenix.lnk" "$INSTDIR\DroverPhoenix.exe"
 WriteRegStr HKCU "Software\DroverPhoenix" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "DisplayName" "Drover for Phoenix"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "DisplayVersion" "0.1.2"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "Publisher" "Drover for Phoenix contributors"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "NoModify" 1
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix" "NoRepair" 1
SectionEnd

Function un.onInit
 SetShellVarContext current
 SetRegView 64
 ExecWait '"$INSTDIR\DroverPhoenix.exe" --stop' $0
 ${If} $0 != "0"
  IfSilent +2
   MessageBox MB_OK|MB_ICONEXCLAMATION "The voice helper is still stopping. Wait a moment and try uninstalling again."
  SetErrorLevel 2
  Abort
 ${EndIf}
 ExecWait '"$INSTDIR\DroverPhoenix.exe" --in-use' $0
 ${If} $0 == "1"
  IfSilent +2
   MessageBox MB_OK|MB_ICONEXCLAMATION "Close Phoenix before uninstalling its voice helper, then run uninstall again."
  SetErrorLevel 2
  Abort
 ${EndIf}
FunctionEnd

Section "Uninstall"
 Delete "$DESKTOP\Drover for Phoenix.lnk"
 Delete "$SMPROGRAMS\Drover for Phoenix.lnk"
 Delete "$INSTDIR\DroverPhoenix.exe"
 Delete "$INSTDIR\PhoenixDroverBridge.dll"
 Delete "$INSTDIR\drover-packet.bin"
 Delete "$INSTDIR\README.md"
 Delete "$INSTDIR\LICENSE"
 Delete "$INSTDIR\settings.ini"
 Delete "$INSTDIR\launcher.log"
 Delete "$INSTDIR\phoenix-drover-bridge.log"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
 DeleteRegKey HKCU "Software\DroverPhoenix"
 DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DroverPhoenix"
SectionEnd
