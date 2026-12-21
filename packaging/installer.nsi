; Build from the project directory using a *clean* staged runtime tree:
; makensis /INPUTCHARSET UTF8 /DSOURCE=C:\build\portable /DOUTPUT=C:\build\setup.exe packaging\installer.nsi
; /S suppresses interactive UI and launch. Isolation tests may add /NOICONS
; /NOREGISTRY and /D=C:\some\empty\test-folder (last switch).
Unicode true
RequestExecutionLevel user
ManifestDPIAware true
ManifestDPIAwareness PerMonitorV2
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "x64.nsh"
!ifndef SOURCE
  !error "Specify /DSOURCE=absolute-path-to-clean-portable-directory"
!endif
!ifndef VERSION
  !define VERSION "0.1.10"
!endif
!ifndef OUTPUT
  !define OUTPUT "赛博拼豆-Windows-一键安装.exe"
!endif
!define PRODUCT "赛博拼豆"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\BeadStudio"
Name "${PRODUCT}"
Caption "${PRODUCT} 安装程序"
UninstallCaption "卸载${PRODUCT}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${PRODUCT}"
VIAddVersionKey "FileDescription" "${PRODUCT} 安装程序"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "${PRODUCT}"
OutFile "${OUTPUT}"
Icon "..\assets\icons\flower.ico"
UninstallIcon "..\assets\icons\flower.ico"
SetCompressor /SOLID lzma
InstallDir "$LOCALAPPDATA\Programs\BeadStudio"
BrandingText "${PRODUCT}  ${VERSION}"
ShowInstDetails nevershow
ShowUninstDetails nevershow
AutoCloseWindow true
Page custom welcome options
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
LoadLanguageFile "${NSISDIR}\Contrib\Language files\SimpChinese.nlf"
InstallButtonText "一键安装"
UninstallText "将移除赛博拼豆和指向本程序的快捷方式，保留本机作品、偏好和备份。"
Var addDesktop
Var allowLinks
Var allowRegistry
Var parent
Var stage
Var backup
Var cleanRoot
Var pathEdit
Var choice
Var updating
Var result
Var retry

; Compile the deletion list from the exact package, never from the live
; installation directory or a mutable text file shipped beside the program.
; PowerShell is used only by makensis. No shell runs at installation time.
!tempfile MANIFEST
!system `powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $base=(Get-Item -LiteralPath '${SOURCE}').FullName.TrimEnd('\'); $items=Get-ChildItem -Force -Recurse -LiteralPath $base | Sort-Object -Descending FullName; $text=foreach($item in $items){ $rel=$item.FullName.Substring($base.Length+1); if($rel -match '[\x22\x24\r\n]' -or ($item.Attributes -band 1024)){ throw 'Unsupported file name, junction or symlink' }; if($item.PSIsContainer){$op='RMDir'}else{$op='Delete'}; $op+' '+[char]34+[char]36+'cleanRoot\'+$rel+[char]34 }; Set-Content -Encoding UTF8 -LiteralPath '${MANIFEST}' -Value $text"` = 0

!macro CleanFiles root
  StrCpy $cleanRoot "${root}"
  !include "${MANIFEST}"
  Delete "$cleanRoot\Uninstall.exe"
  Delete "$cleanRoot\.beadstudio-installed"
  RMDir "$cleanRoot"
!macroend

Function .onInit
  SetShellVarContext current
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "请使用 64 位 Windows。" /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
  StrCpy $allowLinks 1
  StrCpy $allowRegistry 1
  StrCpy $addDesktop 1
  IfFileExists "$INSTDIR\.beadstudio-installed" 0 +2
    StrCpy $addDesktop 0
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} "$0" "/NOICONS" $1
  ${IfNot} ${Errors}
    StrCpy $allowLinks 0
    StrCpy $addDesktop 0
  ${EndIf}
  ClearErrors
  ${GetOptions} "$0" "/NOREGISTRY" $1
  ${IfNot} ${Errors}
    StrCpy $allowRegistry 0
  ${EndIf}
FunctionEnd

Function welcome
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 6u 8u 280u 24u "${PRODUCT}"
  Pop $0
  CreateFont $1 "Microsoft YaHei UI" 16 700
  SendMessage $0 ${WM_SETFONT} $1 1
  ${NSD_CreateLabel} 6u 39u 282u 20u "仅为当前用户安装，完成后自动打开。作品保存在本机。"
  Pop $0
  ${NSD_CreateLabel} 6u 69u 270u 12u "安装到"
  Pop $0
  ${NSD_CreateDirRequest} 6u 84u 286u 15u "$INSTDIR"
  Pop $pathEdit
  ${If} $allowLinks == 1
    ${NSD_CreateCheckbox} 6u 115u 270u 14u "在桌面创建赛博拼豆图标"
    Pop $choice
    ${If} $addDesktop == 1
      ${NSD_Check} $choice
    ${EndIf}
  ${EndIf}
  nsDialogs::Show
FunctionEnd

Function options
  ${NSD_GetText} $pathEdit $INSTDIR
  ${If} $allowLinks == 1
    ${NSD_GetState} $choice $addDesktop
  ${EndIf}
  ${GetParent} "$INSTDIR" $parent
  ${If} $parent == ""
    MessageBox MB_OK|MB_ICONEXCLAMATION "请选择专用的安装文件夹。"
    Abort
  ${EndIf}
FunctionEnd

; The child process can exit before the filesystem releases all handles.
; Bound the wait for self-checks and same-volume directory renames. Never
; replace an occupied destination or remove a previous installation on error.
!macro Verify root failure tag
  StrCpy $retry 3
verify_${tag}:
  ClearErrors
  ExecWait '"${root}\BeadStudio.exe" --setup-check' $result
  IfErrors wait_${tag}
  StrCmp $result 0 verified_${tag}
wait_${tag}:
  IntOp $retry $retry - 1
  StrCmp $retry 0 ${failure}
  Sleep 300
  Goto verify_${tag}
verified_${tag}:
!macroend
!macro MoveFolder source dest failure tag
  StrCpy $retry 12
move_${tag}:
  ClearErrors
  Rename "${source}" "${dest}"
  IfErrors 0 moved_${tag}
  IntOp $retry $retry - 1
  StrCmp $retry 0 ${failure}
  Sleep 150
  Goto move_${tag}
moved_${tag}:
!macroend
!macro CheckClosed label
  System::Call 'kernel32::CreateFileW(w "$INSTDIR\BeadStudio.exe", i 0x80000000, i 0, p 0, i 3, i 0, p 0) p.r1'
  ${If} $1 == -1
    MessageBox MB_OK|MB_ICONEXCLAMATION "请先从托盘退出赛博拼豆，再重试。" /SD IDOK
    SetErrorLevel 2
    Abort
  ${EndIf}
  System::Call 'kernel32::CloseHandle(p r1)'
!macroend

Section
  StrCpy $updating 0
  ${GetParent} "$INSTDIR" $parent
  StrCmp $parent "" invalid
  IfFileExists "$INSTDIR\.beadstudio-installed" existing
  ${DirState} "$INSTDIR" $0
  StrCmp $0 1 invalid prepare
existing:
  IfFileExists "$INSTDIR\BeadStudio.exe" 0 invalid
  !insertmacro CheckClosed install
  StrCpy $updating 1
prepare:
  ClearErrors
  CreateDirectory "$parent"
  GetTempFileName $stage "$parent"
  IfErrors invalid
  StrCmp $stage "" invalid
  Delete "$stage"
  StrCpy $backup "$stage.previous"
  ClearErrors
  SetOutPath "$stage"
  IfErrors invalid
  File /r "${SOURCE}\*"
  WriteUninstaller "$stage\Uninstall.exe"
  FileOpen $0 "$stage\.beadstudio-installed" w
  FileWrite $0 "$allowLinks$allowRegistry"
  FileClose $0
  IfErrors failed
  !insertmacro Verify "$stage" failed stage
  SetOutPath "$parent"
  ${If} $updating == 1
    !insertmacro MoveFolder "$INSTDIR" "$backup" failed preserve
  ${Else}
    RMDir "$INSTDIR"
  ${EndIf}
  !insertmacro MoveFolder "$stage" "$INSTDIR" rollback deploy
  !insertmacro Verify "$INSTDIR" revert target
  ${If} $updating == 1
    !insertmacro CleanFiles "$backup"
  ${EndIf}
  SetOutPath "$INSTDIR"
  ${If} $allowRegistry == 1
    WriteRegStr HKCU "${UNKEY}" "DisplayName" "${PRODUCT}"
    WriteRegStr HKCU "${UNKEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${UNKEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\BeadStudio.exe,0"
    WriteRegDWORD HKCU "${UNKEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNKEY}" "NoRepair" 1
  ${EndIf}
  ${If} $allowLinks == 1
    StrCpy $result 1
    ExecWait '"$INSTDIR\BeadStudio.exe" --setup-menu' $result
    ${If} $result != 0
      MessageBox MB_OK|MB_ICONEXCLAMATION "开始菜单图标创建失败，可以从安装目录启动。" /SD IDOK
    ${EndIf}
    ${If} $addDesktop == 1
      StrCpy $result 1
      ExecWait '"$INSTDIR\BeadStudio.exe" --setup-desktop' $result
      ${If} $result != 0
        MessageBox MB_OK|MB_ICONEXCLAMATION "桌面图标未创建，请在设置中选择“恢复桌面图标”。" /SD IDOK
      ${EndIf}
    ${EndIf}
  ${EndIf}
  IfSilent done
  Exec '"$INSTDIR\BeadStudio.exe"'
  Goto done
revert:
  !insertmacro MoveFolder "$INSTDIR" "$stage" recoveryRequired revert
rollback:
  ${If} $updating == 1
    !insertmacro MoveFolder "$backup" "$INSTDIR" recoveryRequired restore
  ${EndIf}
failed:
  SetOutPath "$parent"
  !insertmacro CleanFiles "$stage"
  MessageBox MB_OK|MB_ICONSTOP "安装文件写入或校验失败，请检查可用空间和目录权限。个人作品未改动。" /SD IDOK
  SetErrorLevel 3
  Abort
recoveryRequired:
  ${If} $updating == 1
    MessageBox MB_OK|MB_ICONSTOP "安装未完成，旧版安装目录已保留在 $backup。请关闭占用文件的程序后重试。" /SD IDOK
  ${Else}
    MessageBox MB_OK|MB_ICONSTOP "安装校验未通过。请关闭占用文件的程序后重试。" /SD IDOK
  ${EndIf}
  SetErrorLevel 3
  Abort
invalid:
  MessageBox MB_OK|MB_ICONSTOP "请使用可写的空文件夹，或原有赛博拼豆的安装目录。" /SD IDOK
  SetErrorLevel 4
  Abort
done:
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  SetRegView 64
  IfFileExists "$INSTDIR\.beadstudio-installed" +2
    Abort
  ClearErrors
  FileOpen $0 "$INSTDIR\.beadstudio-installed" r
  FileRead $0 $1 2
  FileClose $0
  IfErrors 0 +2
    Abort
  StrCpy $allowLinks $1 1
  StrCpy $allowRegistry $1 1 1
  IfFileExists "$INSTDIR\BeadStudio.exe" 0 clean
  !insertmacro CheckClosed uninstall
  ${If} $allowLinks == 1
    ExecWait '"$INSTDIR\BeadStudio.exe" --uninstall-shortcuts' $result
  ${EndIf}
clean:
  SetOutPath "$TEMP"
  !insertmacro CleanFiles "$INSTDIR"
  ${If} $allowRegistry == 1
    ReadRegStr $0 HKCU "${UNKEY}" "InstallLocation"
    ${If} $0 == $INSTDIR
      DeleteRegKey HKCU "${UNKEY}"
    ${EndIf}
  ${EndIf}
SectionEnd
!delfile "${MANIFEST}"
