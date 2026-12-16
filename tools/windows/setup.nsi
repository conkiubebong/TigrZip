; SPDX-License-Identifier: MIT OR Apache-2.0
!define PRODUCT_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TigrZip"
Unicode true
RequestExecutionLevel user
Name "TigrZip ${VERSION}"
InstallDir "$LOCALAPPDATA\Programs\TigrZip"
InstallDirRegKey HKCU "${PRODUCT_KEY}" "InstallLocation"
OutFile "${OUTPUT}"
SetCompressor /SOLID lzma
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "TigrZip"
VIAddVersionKey "LegalCopyright" "TigrZip contributors"
VIAddVersionKey "FileDescription" "TigrZip Setup for Windows x64"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"

!include "LogicLib.nsh"
!include "MUI2.nsh"
!include "x64.nsh"

!define MUI_ICON "${PAYLOAD}\icon.ico"
!define MUI_UNICON "${PAYLOAD}\icon.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\tigrzip-gui.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open TigrZip"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
    ${IfNot} ${IsNativeAMD64}
        MessageBox MB_OK|MB_ICONSTOP "This setup requires Windows x64." /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    SetShellVarContext current
FunctionEnd

Section "TigrZip"
    ReadRegStr $0 HKCU "${PRODUCT_KEY}" "InstallLocation"
    ${If} $0 != ""
    ${AndIf} $0 != "$INSTDIR"
        MessageBox MB_OK|MB_ICONSTOP "TigrZip is already installed in $0. Use that folder or uninstall it first." /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}

    ClearErrors
    SetOutPath "$INSTDIR"
    File /r "${PAYLOAD}\*"
    ${If} ${Errors}
        MessageBox MB_OK|MB_ICONSTOP "Setup could not copy the TigrZip files." /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    SetOutPath "$INSTDIR"
    CreateDirectory "$SMPROGRAMS\TigrZip"
    CreateShortcut "$SMPROGRAMS\TigrZip\TigrZip.lnk" "$INSTDIR\tigrzip-gui.exe" "" "$INSTDIR\icon.ico"
    WriteRegStr HKCU "${PRODUCT_KEY}" "DisplayName" "TigrZip"
    WriteRegStr HKCU "${PRODUCT_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${PRODUCT_KEY}" "Publisher" "TigrZip"
    WriteRegStr HKCU "${PRODUCT_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${PRODUCT_KEY}" "DisplayIcon" "$INSTDIR\icon.ico"
    WriteRegStr HKCU "${PRODUCT_KEY}" "URLInfoAbout" "https://github.com/conkiubebong/TigrZip"
    WriteRegStr HKCU "${PRODUCT_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${PRODUCT_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${PRODUCT_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${PRODUCT_KEY}" "NoRepair" 1
    ${If} ${Errors}
        MessageBox MB_OK|MB_ICONSTOP "Setup could not register TigrZip or create its shortcut." /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
SectionEnd

Section "Uninstall"
    SetShellVarContext current
    SetOutPath "$TEMP"
    ClearErrors
    !include "${REMOVE_FILES}"
    ${If} ${Errors}
        MessageBox MB_OK|MB_ICONSTOP "Some files are in use. Close TigrZip and try uninstalling again." /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}

    ReadRegStr $0 HKCU "${PRODUCT_KEY}" "InstallLocation"
    ${If} $0 == "$INSTDIR"
        Delete "$SMPROGRAMS\TigrZip\TigrZip.lnk"
        RMDir "$SMPROGRAMS\TigrZip"
        DeleteRegKey HKCU "${PRODUCT_KEY}"
    ${EndIf}
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
