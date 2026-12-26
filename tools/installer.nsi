; EmuLoader ReLoaded's setup program (NSIS 3), for those who'd rather not unzip: the same files as the
; zip, a folder beside MAME's, Start menu and desktop shortcuts, and an uninstaller listed in Apps.
; tools/package-windows.sh builds it next to the zip, from the package folder:
;   makensis -DVERSION=1.3.3 -DVIVERSION=1.3.3.0 -DSRCDIR=<package folder> -DFILELIST=<uninstall list>
;            -DSIZEKB=<size> -DOUTFILE=<setup.exe> tools/installer.nsi
; FILELIST lists the package's own files (tools/package-windows.sh writes it). It's installed as
; FILELISTNAME, Install Update adds a new version's files to it, and the uninstaller deletes what
; it lists one by one, so an install in the original EmuLoader's folder never takes the
; original's files with it. The MAME chosen here is left for the first start in HINTNAME
; (FirstStart.cpp).

Unicode true
Target amd64-unicode ; (EmuLoader ReLoaded is 64-bit, as is the setup)
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

!define PRODUCT "EmuLoader ReLoaded"
!define EXE "EmuLoader-ReLoaded.exe"
!define UNINSTALLER "Uninstall EmuLoader ReLoaded.exe"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\EmuLoader-ReLoaded"
!define FOLDERNAME "EmuLoader-ReLoaded"
!define FILELISTNAME "Uninstall EmuLoader ReLoaded - files.txt"
!define HINTNAME "EmuLoader-ReLoaded-Setup.ini"

Name "${PRODUCT}"
OutFile "${OUTFILE}"
RequestExecutionLevel user ; (installs where the user can write: Install Update then works too)
SetCompressor /SOLID lzma
InstallDir "$LOCALAPPDATA\Programs\${FOLDERNAME}"
BrandingText "${PRODUCT} ${VERSION}"
ShowInstDetails nevershow
ShowUninstDetails nevershow

VIProductVersion "${VIVERSION}"
VIAddVersionKey "ProductName" "${PRODUCT}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${PRODUCT} Setup"
VIAddVersionKey "LegalCopyright" "EmuLoader by Ciro Alfredo Consentino; EmuLoader ReLoaded by its contributors"

Var MameExe     ; MAME's program, found or chosen (empty: none)
Var MameDir     ; its folder
Var MameField
Var Previous    ; the folder of an earlier install (an update goes there)
Var DeleteData  ; uninstall: the settings and lists too
Var DeleteBox

!define MUI_ICON "${SRCDIR}\data_template\EmuLoader.ico"
!define MUI_UNICON "${SRCDIR}\data_template\EmuLoader.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "${PRODUCT} ${VERSION}"
!define MUI_WELCOMEPAGE_TEXT "$(WelcomeText)"
!insertmacro MUI_PAGE_WELCOME
Page custom MamePage MamePageLeave
!define MUI_DIRECTORYPAGE_TEXT_TOP "$(DirText)"
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE DirLeave
!insertmacro MUI_PAGE_DIRECTORY
!define MUI_COMPONENTSPAGE_NODESC
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "$(RunText)"
!insertmacro MUI_PAGE_FINISH

UninstPage custom un.DataPage un.DataPageLeave
!insertmacro MUI_UNPAGE_INSTFILES

; the setup's language: Windows' own, when it's one of these (English otherwise)
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "Hungarian"
!insertmacro MUI_LANGUAGE "Japanese"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "PortugueseBR"
!insertmacro MUI_LANGUAGE "Portuguese"
!insertmacro MUI_LANGUAGE "Italian"
!insertmacro MUI_LANGUAGE "Dutch"
!insertmacro MUI_LANGUAGE "Polish"
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_LANGUAGE "Ukrainian"
!insertmacro MUI_LANGUAGE "Romanian"
!insertmacro MUI_LANGUAGE "Greek"
!insertmacro MUI_LANGUAGE "Czech"
!insertmacro MUI_LANGUAGE "Slovak"
!insertmacro MUI_LANGUAGE "Swedish"
!insertmacro MUI_LANGUAGE "Danish"
!insertmacro MUI_LANGUAGE "Norwegian"
!insertmacro MUI_LANGUAGE "Finnish"
!insertmacro MUI_LANGUAGE "Icelandic"
!insertmacro MUI_LANGUAGE "Estonian"
!insertmacro MUI_LANGUAGE "Latvian"
!insertmacro MUI_LANGUAGE "Lithuanian"
!insertmacro MUI_LANGUAGE "Belarusian"
!insertmacro MUI_LANGUAGE "Bulgarian"
!insertmacro MUI_LANGUAGE "Croatian"
!insertmacro MUI_LANGUAGE "Serbian"
!insertmacro MUI_LANGUAGE "Macedonian"
!insertmacro MUI_LANGUAGE "Slovenian"
!insertmacro MUI_LANGUAGE "Albanian"
!insertmacro MUI_LANGUAGE "Turkish"
!insertmacro MUI_LANGUAGE "Catalan"
!insertmacro MUI_LANGUAGE "Galician"
!insertmacro MUI_LANGUAGE "Basque"
!insertmacro MUI_LANGUAGE "Georgian"
!insertmacro MUI_LANGUAGE "Armenian"
!insertmacro MUI_LANGUAGE "Korean"
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "TradChinese"
!include "installer-lang.nsh"

; ---------------------------------------------------------------- where things are
; MAME in a MAME folder on a fixed drive (also under Emulators or Games)
Function FindMame
  ${If} $MameExe != ""
    Push "StopGetDrives"
    Return
  ${EndIf}
  ${If} ${FileExists} "$9MAME\mame.exe"
    StrCpy $MameExe "$9MAME\mame.exe"
  ${ElseIf} ${FileExists} "$9Emulators\MAME\mame.exe"
    StrCpy $MameExe "$9Emulators\MAME\mame.exe"
  ${ElseIf} ${FileExists} "$9Games\MAME\mame.exe"
    StrCpy $MameExe "$9Games\MAME\mame.exe"
  ${EndIf}
  Push $0
FunctionEnd

; The default folder: beside MAME's (G:\MAME -> G:\EmuLoader-ReLoaded); an earlier install's
; folder when there is one; else the user's own programs folder
Function SetDefaultFolder
  ${If} $Previous != ""
    StrCpy $INSTDIR $Previous
  ${ElseIf} $MameDir != ""
    ${GetParent} "$MameDir" $0
    ${If} $0 == ""
      StrCpy $INSTDIR "$MameDir\${FOLDERNAME}" ; (MAME at the top of a drive)
    ${Else}
      StrCpy $INSTDIR "$0\${FOLDERNAME}"
    ${EndIf}
  ${Else}
    StrCpy $INSTDIR "$LOCALAPPDATA\Programs\${FOLDERNAME}"
  ${EndIf}
FunctionEnd

Function .onInit
  ReadRegStr $Previous HKCU "${UNINSTKEY}" "InstallLocation"
  ${IfNot} ${FileExists} "$Previous\${EXE}"
    StrCpy $Previous ""
  ${EndIf}
  StrCpy $MameExe ""
  ${GetDrives} "HDD" "FindMame"
  ${If} $MameExe != ""
    ${GetParent} "$MameExe" $MameDir
  ${EndIf}
  Call SetDefaultFolder
FunctionEnd

; ---------------------------------------------------------------- Where is MAME?
Function MamePage
  !insertmacro MUI_HEADER_TEXT "$(MameTitle)" "$(MameSubtitle)"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 44u "$(MameIntro)"
  Pop $0
  ${NSD_CreateText} 0 48u 80% 13u "$MameExe"
  Pop $MameField
  ${NSD_CreateButton} 82% 47u 18% 15u "$(Browse)"
  Pop $0
  ${NSD_OnClick} $0 MameBrowse
  ${If} $Previous != ""
    StrCpy $1 "$(MamePrevious)"
  ${ElseIf} $MameExe != ""
    StrCpy $1 "$(MameFound)"
  ${Else}
    StrCpy $1 "$(MameNotFound)"
  ${EndIf}
  ${NSD_CreateLabel} 0 68u 100% 28u "$1"
  Pop $0
  ${NSD_CreateLabel} 0 100u 100% 36u "$(MameAfter)"
  Pop $0
  nsDialogs::Show
FunctionEnd

Function MameBrowse
  ${NSD_GetText} $MameField $0
  nsDialogs::SelectFileDialog open "$0" "$(MameFilter)"
  Pop $0
  ${If} $0 != ""
    ${NSD_SetText} $MameField $0
  ${EndIf}
FunctionEnd

Function MamePageLeave
  ${NSD_GetText} $MameField $MameExe
  StrCpy $MameDir ""
  ${If} $MameExe != ""
    ${If} ${FileExists} "$MameExe\*.*"
      StrCpy $MameDir $MameExe ; (a folder given: its MAME, when there's one)
      ${If} ${FileExists} "$MameDir\mame.exe"
        StrCpy $MameExe "$MameDir\mame.exe"
      ${ElseIf} ${FileExists} "$MameDir\hbmame.exe"
        StrCpy $MameExe "$MameDir\hbmame.exe"
      ${Else}
        StrCpy $MameExe ""
      ${EndIf}
    ${ElseIf} ${FileExists} "$MameExe"
      ${GetParent} "$MameExe" $MameDir
    ${Else}
      MessageBox MB_OK|MB_ICONEXCLAMATION "$(ErrNoFile)"
      Abort
    ${EndIf}
  ${EndIf}
  Call SetDefaultFolder
FunctionEnd

; ---------------------------------------------------------------- the folder: not MAME's, writable
Function DirLeave
  ${If} ${FileExists} "$INSTDIR\mame.exe"
  ${OrIf} ${FileExists} "$INSTDIR\hbmame.exe"
  ${OrIf} ${FileExists} "$INSTDIR\mamearcade.exe"
    MessageBox MB_OK|MB_ICONEXCLAMATION "$(ErrHasMame)"
    Abort
  ${EndIf}
  ${If} $MameDir != ""
    StrLen $1 $MameDir
    ${If} $1 > 3 ; (MAME at the top of a drive: any folder on it is beside it)
      StrCpy $2 $INSTDIR $1   ; (the folder's start, as long as MAME's folder)
      StrCpy $3 $INSTDIR 1 $1 ; (and the letter after it: none, or "\" for a folder inside)
      StrCpy $4 0
      ${If} $2 == $MameDir
        ${If} $3 == ""
        ${OrIf} $3 == "\"
          StrCpy $4 1
        ${EndIf}
      ${EndIf}
      ${If} $4 == 1
        MessageBox MB_OK|MB_ICONEXCLAMATION "$(ErrInsideMame)"
        Abort
      ${EndIf}
    ${EndIf}
  ${EndIf}
  ; a folder the user can write to (not under Program Files): its settings live there
  ClearErrors
  CreateDirectory "$INSTDIR"
  FileOpen $0 "$INSTDIR\el-setup-check.tmp" w
  ${If} ${Errors}
    MessageBox MB_OK|MB_ICONEXCLAMATION "$(ErrNoWrite)"
    Abort
  ${EndIf}
  FileClose $0
  Delete "$INSTDIR\el-setup-check.tmp"
FunctionEnd

; ---------------------------------------------------------------- installing
Section "${PRODUCT}" SecMain
  SectionIn RO
  SetOutPath "$INSTDIR"
  File /r "${SRCDIR}\*.*"
  File "/oname=${FILELISTNAME}" "${FILELIST}"
  WriteUninstaller "$INSTDIR\${UNINSTALLER}"
  ; the MAME chosen, for the first start (an update keeps the settings it has)
  ${If} $MameExe != ""
  ${AndIf} $Previous == ""
    FileOpen $0 "$INSTDIR\${HINTNAME}" w
    FileWriteUTF16LE /BOM $0 "[Setup]$\r$\nMAME=$MameExe$\r$\n"
    FileClose $0
  ${EndIf}
  CreateShortCut "$SMPROGRAMS\${PRODUCT}.lnk" "$INSTDIR\${EXE}"
  ; Apps & features: Windows' own list (the program's settings stay in its ini files)
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayName" "${PRODUCT}"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTKEY}" "Publisher" "mc68k"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTKEY}" "UninstallString" '"$INSTDIR\${UNINSTALLER}"'
  WriteRegStr HKCU "${UNINSTKEY}" "URLInfoAbout" "https://github.com/mc68k/EmuLoader-ReLoaded-Release"
  WriteRegDWORD HKCU "${UNINSTKEY}" "EstimatedSize" ${SIZEKB}
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Section "$(SecDesktop)" SecDesktop
  CreateShortCut "$DESKTOP\${PRODUCT}.lnk" "$INSTDIR\${EXE}"
SectionEnd

; ---------------------------------------------------------------- uninstalling
Function un.DataPage
  !insertmacro MUI_HEADER_TEXT "$(UnTitle)" "$(UnSubtitle)"
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 26u "$(UnFiles)"
  Pop $0
  ${If} ${FileExists} "$INSTDIR\EmuLoader.exe"
    ${NSD_CreateLabel} 0 30u 100% 26u "$(UnOriginal)"
    Pop $0
  ${EndIf}
  ${NSD_CreateCheckbox} 0 62u 100% 24u "$(UnDelete)"
  Pop $DeleteBox
  ${NSD_CreateLabel} 12u 88u 95% 30u "$(UnKeep)"
  Pop $0
  nsDialogs::Show
FunctionEnd

Function un.DataPageLeave
  ${NSD_GetState} $DeleteBox $DeleteData
FunctionEnd

; $1 -> $3 = 1 when the path could leave the folder (a drive, "..", or starting with \)
Function un.Unsafe
  StrCpy $3 0
  StrCpy $2 $1 1
  ${If} $2 == "\"
  ${OrIf} $2 == "/"
    StrCpy $3 1
  ${EndIf}
  StrLen $5 $1
  StrCpy $4 0
  ${DoWhile} $4 < $5
    StrCpy $6 $1 2 $4
    StrCpy $7 $1 1 $4
    ${If} $6 == ".."
    ${OrIf} $7 == ":"
      StrCpy $3 1
      ${ExitDo}
    ${EndIf}
    IntOp $4 $4 + 1
  ${Loop}
FunctionEnd

; Deletes what FILELISTNAME lists: files, then folders (ending in \) when they're empty
Function un.RemoveListed
  ClearErrors
  FileOpen $0 "$INSTDIR\${FILELISTNAME}" r
  ${If} ${Errors}
    Return
  ${EndIf}
  ${Do}
    ClearErrors
    FileReadUTF16LE $0 $1
    ${If} ${Errors}
      ${ExitDo}
    ${EndIf}
    ${Do} ; (the line's end off)
      StrCpy $2 $1 1 -1
      ${If} $2 != "$\n"
      ${AndIf} $2 != "$\r"
        ${ExitDo}
      ${EndIf}
      StrCpy $1 $1 -1
    ${Loop}
    StrCpy $2 $1 1 ; (the file's byte order mark, if it's read as text)
    ${If} $2 == "${U+FEFF}"
      StrCpy $1 $1 "" 1
    ${EndIf}
    ${If} $1 != ""
      Call un.Unsafe
      ${If} $3 == 0
        StrCpy $2 $1 1 -1
        ${If} $2 == "\"
          RMDir "$INSTDIR\$1"
        ${Else}
          Delete "$INSTDIR\$1"
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${Loop}
  FileClose $0
FunctionEnd

Section "Uninstall"
  ; the package's own files, one by one, then its folders once they're empty
  Call un.RemoveListed
  Delete "$INSTDIR\${FILELISTNAME}"
  Delete "$INSTDIR\${HINTNAME}" ; (when it never started)
  RMDir /r "$INSTDIR\previous-version" ; (Install Update's copy of the version it replaced)
  RMDir /r "$INSTDIR\update-download"  ; (and its download, when one was stopped)
  Delete "$INSTDIR\${UNINSTALLER}"
  ${If} $DeleteData == ${BST_CHECKED}
    RMDir /r "$INSTDIR\EmuLoaderRL"
    ; what the first start copied from data_template, unless the original EmuLoader shares the folder
    ${IfNot} ${FileExists} "$INSTDIR\EmuLoader.exe"
      RMDir /r "$INSTDIR\arcade"
      RMDir /r "$INSTDIR\docs"
      RMDir /r "$INSTDIR\nightmode"
      RMDir /r "$INSTDIR\resources"
      Delete "$INSTDIR\EmuLoader.ico"
    ${EndIf}
  ${EndIf}
  RMDir "$INSTDIR" ; (only when nothing is left in it)
  Delete "$SMPROGRAMS\${PRODUCT}.lnk"
  Delete "$DESKTOP\${PRODUCT}.lnk"
  DeleteRegKey HKCU "${UNINSTKEY}"
SectionEnd
