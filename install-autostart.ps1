# Start GlazeWM the moment you sign in, using a scheduled task.
# The Startup folder runs last, so GlazeWM could take a minute or more to appear from there.
# Run once: powershell -NoProfile -ExecutionPolicy Bypass -File .\install-autostart.ps1

$user = "$env:USERDOMAIN\$env:USERNAME"
$dir  = 'C:\Program Files\glzr.io\GlazeWM'

$action    = New-ScheduledTaskAction -Execute "$dir\glazewm.exe" -Argument 'start' -WorkingDirectory $dir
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
