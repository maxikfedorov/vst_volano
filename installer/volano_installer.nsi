; VOLANO 1.2.1 Windows x64 installer
; Modern UI 2, per-machine install, uninstaller registered in Apps & features.
Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin

!include "MUI2.nsh"
!include "x64.nsh"
!include "Sections.nsh"

!define PRODUCT "VOLANO"
!define VERSION "1.2.1"
!define PUBLISHER "FEDOROV Audio Labs"
!define VST3_DIR "$PROGRAMFILES64\Common Files\VST3"
!define APP_DIR "$PROGRAMFILES64\FEDOROV\VOLANO"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\VOLANO"

Name "VOLANO ${VERSION}"
Icon "..\assets\volano.ico"
UninstallIcon "..\assets\volano.ico"
OutFile "..\dist\VOLANO_v${VERSION}_Windows_x64_Setup.exe"
InstallDir "${APP_DIR}"
InstallDirRegKey HKLM "Software\FEDOROV\VOLANO" "InstallDir"
BrandingText "${PUBLISHER}"

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "VOLANO"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "VOLANO Progressive Multi-Head Magnetic Echo"
VIAddVersionKey "FileVersion" "${VERSION}.0"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Maxim Fedorov (FEDOROV Audio Labs)"

!define MUI_ABORTWARNING
!define MUI_ICON "..\assets\volano.ico"
!define MUI_UNICON "..\assets\volano.ico"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "..\installer\volano_header.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP "..\installer\volano_welcome.bmp"
!define MUI_WELCOMEPAGE_TITLE "VOLANO ${VERSION}"
!define MUI_WELCOMEPAGE_TEXT "Progressive Multi-Head Magnetic Echo & Zero-Fizz Saturation.$\r$\n$\r$\nThis installer places the VST3 plug-in in the system VST3 folder and the standalone application under FEDOROV\VOLANO."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "VOLANO requires 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
FunctionEnd

Section "VOLANO VST3 Plugin" SEC_VST3
  SectionIn 1
  SetOutPath "${VST3_DIR}"
  ; Remove the obsolete bundle name from v1.x so DAWs cannot list a duplicate.
  RMDir /r "${VST3_DIR}\VolanteClone.vst3"
  RMDir /r "${VST3_DIR}\VOLANO.vst3"
  File /r "..\build_win\VOLANO_artefacts\Release\VST3\VOLANO.vst3"
SectionEnd

Section "VOLANO Standalone App" SEC_APP
  SectionIn 1
  SetOutPath "${APP_DIR}"
  File "..\build_win\VOLANO_artefacts\Release\Standalone\VOLANO.exe"
  WriteUninstaller "${APP_DIR}\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS\FEDOROV\VOLANO"
  CreateShortCut "$SMPROGRAMS\FEDOROV\VOLANO\VOLANO.lnk" "${APP_DIR}\VOLANO.exe"
  CreateShortCut "$DESKTOP\VOLANO.lnk" "${APP_DIR}\VOLANO.exe"

  WriteRegStr HKLM "Software\FEDOROV\VOLANO" "InstallDir" "${APP_DIR}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "VOLANO ${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "${APP_DIR}\VOLANO.exe"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "${APP_DIR}"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"${APP_DIR}\Uninstall.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"${APP_DIR}\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" 30500
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_VST3} "Installs VOLANO.vst3 into C:\Program Files\Common Files\VST3 and removes the obsolete VolanteClone.vst3 bundle."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_APP} "Installs the standalone application, Start-menu shortcut and uninstaller under C:\Program Files\FEDOROV\VOLANO."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetRegView 64
  Delete "$DESKTOP\VOLANO.lnk"
  Delete "$SMPROGRAMS\FEDOROV\VOLANO\VOLANO.lnk"
  RMDir "$SMPROGRAMS\FEDOROV\VOLANO"
  RMDir "$SMPROGRAMS\FEDOROV"

  RMDir /r "${VST3_DIR}\VOLANO.vst3"
  RMDir /r "${VST3_DIR}\VolanteClone.vst3"
  RMDir /r "${APP_DIR}"

  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKLM "Software\FEDOROV\VOLANO"
SectionEnd
