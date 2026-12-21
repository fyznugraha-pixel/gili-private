!macro GILI_STOP_RUNNING
  nsExec::Exec '"$SYSDIR\taskkill.exe" /F /IM gili-taskbar.exe /T'
  Pop $0

  ; Stop main gili.exe first (excluding --taskbar-watchdog) so the watchdog restores Windows Taskbar before exiting
  nsExec::Exec `"$SYSDIR\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -WindowStyle Hidden -Command "$$p = Get-CimInstance Win32_Process -Filter ('Name=' + [char]39 + 'gili.exe' + [char]39) -ErrorAction SilentlyContinue; if ($$p) { $$m = $$p | Where-Object { $$_.CommandLine -notlike '*--taskbar-watchdog*' }; foreach ($$x in $$m) { Stop-Process -Id $$x.ProcessId -Force -ErrorAction SilentlyContinue }; if ($$m) { Start-Sleep -Milliseconds 900 } }"`
  Pop $0

  ; Fallback cleanup for any remaining gili.exe holding file locks
  nsExec::Exec '"$SYSDIR\taskkill.exe" /F /IM gili.exe /T'
  Pop $0
  Sleep 400
!macroend

!macro NSIS_HOOK_PREINSTALL
  !insertmacro GILI_STOP_RUNNING
!macroend

!macro NSIS_HOOK_PREUNINSTALL
  !insertmacro GILI_STOP_RUNNING
!macroend
