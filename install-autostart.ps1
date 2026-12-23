# Start GlazeWM the moment you sign in, using a scheduled task.
# The Startup folder runs last, so GlazeWM could take a minute or more to appear from there.
# Run once: powershell -NoProfile -ExecutionPolicy Bypass -File .\install-autostart.ps1

$user = "$env:USERDOMAIN\$env:USERNAME"
$dir  = 'C:\Program Files\glzr.io\GlazeWM'

# glazewm.exe is a uiAccess app, so Task Scheduler can't start it directly (error 740, 0x800702E4).
# cmd's `start` goes through the Windows shell, which can; conhost --headless hides the cmd window.
$action    = New-ScheduledTaskAction -Execute "$env:SystemRoot\System32\conhost.exe" `
  -Argument "--headless cmd.exe /c start `"`" `"$dir\glazewm.exe`" start" -WorkingDirectory $dir
$trigger   = New-ScheduledTaskTrigger -AtLogOn -User $user
$principal = New-ScheduledTaskPrincipal -UserId $user -LogonType Interactive -RunLevel Limited
# Priority 4 = normal (tasks default to low priority, which makes hotkeys sluggish); no 3-day time limit
$settings  = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries `
  -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances IgnoreNew -Priority 4 -StartWhenAvailable

Register-ScheduledTask -TaskName 'GlazeWM' -Description 'Start GlazeWM at sign-in' `
  -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Force | Out-Null

# Remove the Startup-folder shortcut so GlazeWM isn't launched twice
$lnk = Join-Path ([Environment]::GetFolderPath('Startup')) 'GlazeWM.lnk'
if (Test-Path $lnk) { Remove-Item $lnk }

"GlazeWM task: $((Get-ScheduledTask -TaskName 'GlazeWM').State)"
