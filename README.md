# GlazeWM config

My [GlazeWM](https://github.com/glzr-io/glazewm) setup for Windows with three monitors.

## Layout

- Workspaces 1–3 are on the left monitor, 4–6 on the middle one and 7–9 on the right one.
- Apps open on fixed workspaces, and these open automatically when GlazeWM starts:

| Key | App | Workspace |
|---|---|---|
| Alt+D | Discord Phoenix | 1 |
| Alt+C | Claude | 2 |
| Alt+X | ChatGPT | 3 |
| Alt+Z | Zen | 4 |
| Alt+A | Arke (new window each time) | 7 |
| Alt+N | Neovide | current |
| Alt+V | Riot Client (fullscreen) | current |

## Other keys

- Alt+1–9 or Alt+numpad 1–9: go to a workspace.
- Ctrl+Alt+1–9 or Ctrl+Alt+numpad 1–9: move the focused window to a workspace.
- Other window commands use Ctrl+Shift (e.g. Ctrl+Shift+Q close, Ctrl+Shift+H/J/K/L move).
- Everything else uses GlazeWM's default keybindings.

## Install

1. Copy `config.yaml` to `%USERPROFILE%\.glzr\glazewm\config.yaml`.
2. Build the focus helper, which Alt+D/C/X use to jump to an app's window if it's open or launch it if not:

   ```
   gcc -O2 -municode -mwindows -static -o bin\glaze-focus.exe bin\glaze-focus.c
   ```

3. Change the paths in `config.yaml` (`C:\Users\Cheny\...`) to your own user folder.

GlazeWM can't run program paths that contain spaces, so the config uses 8.3 short paths such as `C:\PROGRA~1\...` or Start-menu app IDs (`explorer.exe shell:AppsFolder\...`).
