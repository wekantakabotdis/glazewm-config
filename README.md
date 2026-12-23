# GlazeWM config

My [GlazeWM](https://github.com/glzr-io/glazewm) setup for Windows with three monitors.

## Layout

- Workspaces 1–3 are on the left monitor, 4–6 on the middle one and 7–9 on the right one.
- Apps open on fixed workspaces, and these open automatically when GlazeWM starts:

| Key | App | Workspace |
|---|---|---|
| Alt+D | Discord Phoenix | 1 |
| Alt+Z | Zen (new window each time; one on 2 and one on 4 at startup) | current |
| Alt+A | Arke (new window each time; one on 3 at startup) | current |
| — | Edge | 7 |
| Alt+C | Claude | 8 |
| Alt+X | ChatGPT (Codex) | 9 |
| Alt+N | Neovide | current |
| Alt+V | Riot Client (fullscreen) | current |

## Other keys

- Zen, Arke and Neovide windows fill the workspace, stacked on top of each other. Alt+T tiles one, for a side-by-side view.
- Alt+Q: bring the next window on this workspace to the front, including minimized ones.
- Alt+H or Alt+M: minimize the focused window. Use Alt+Left to focus left.
- Alt+1–9 or Alt+numpad 1–9: go to a workspace.
- Ctrl+Alt+1–9 or Ctrl+Alt+numpad 1–9: move the focused window to a workspace.
- Other window commands use Ctrl+Shift (e.g. Ctrl+Shift+Q close, Ctrl+Shift+H/J/K/L move).
- Everything else uses GlazeWM's default keybindings.

## Install

1. Copy `config.yaml` to `%USERPROFILE%\.glzr\glazewm\config.yaml`.
2. Build the helpers. `glaze-focus` jumps to an app's window if it's open or launches it if not; `glaze-place` opens windows on given workspaces at startup; `glaze-next` swaps between the windows on a workspace:

   ```
   gcc -O2 -municode -mwindows -static -o bin\glaze-focus.exe bin\glaze-focus.c
   gcc -O2 -municode -mwindows -static -o bin\glaze-place.exe bin\glaze-place.c
   gcc -O2 -municode -mwindows -static -o bin\glaze-next.exe bin\glaze-next.c
   ```

3. Change the paths in `config.yaml` (`C:\Users\Cheny\...`) to your own user folder.
4. Start GlazeWM at sign-in. This registers a scheduled task, which starts right away instead of waiting behind the Startup folder:

   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File .\install-autostart.ps1
   ```

GlazeWM can't run program paths that contain spaces, so the config uses 8.3 short paths such as `C:\PROGRA~1\...` or Start-menu app IDs (`explorer.exe shell:AppsFolder\...`).
