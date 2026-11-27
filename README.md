# Modern (Windows 10 style) explorer.exe for Winlator

A modified build of the `programs/explorer` folder of **Winlator's Wine 10.10 custom**. Wine's explorer already
provides the desktop, the taskbar window (`Shell_TrayWnd`), the tray-icon protocol that apps use, and the
file-browser window. This project keeps all of that and restyles/extends the UI parts, so apps and Winlator keep
talking to the same interfaces. The result is a normal Wine builtin `explorer.exe` (32-bit and 64-bit), built from
the same source tree as your Wine, so there is no wrapper or hook that could loop or break startup.

![desktop and taskbar](previews/1_desktop_taskbar.png)
![start panel](previews/2_start_panel.png)

## What you get

| Your request | What it does |
|---|---|
| **Taskbar** | Start button (Windows logo), one button per running window with **app icon + title** (**drag to reorder**), **date & time**, **show desktop** button at the right edge, **system tray** (Wine's tray icons, unchanged protocol), right-click menu (show desktop, Task Manager, auto-hide, settings). |
| **Start panel** | **Power bar** (rail: File Explorer, Settings, Power menu: Run / Task Manager / Exit desktop), **search box** (type to filter, Enter launches the first hit), **all-apps list** (A-Z with letter headers, from the Start Menu folders, drag/wheel scroll), **pinned tiles** (right-click an app: *Pin to Start* / *Unpin*). |
| **Icons** | `.lnk` icon, else the program's own icon, else a **colored round-square tile with the app's first letter**. Used on the taskbar, Start list, tiles and desktop. |
| **Desktop** | Windows 10 style shortcuts (hover, selection, shadowed labels, letter tiles), desktop color from the accent, right-click menu. |
| **Settings window** | Taskbar **height**, **position** (bottom/top), **auto-hide**, **reveal bar** (thin line at the edge, thickness, reveal delay, hide delay), window titles on/off, show-desktop button on/off, 24-hour clock, seconds, dark/light theme, accent color (8), flat Windows 10 window frames, desktop icons on/off, and a switch to go back to the classic taskbar. Changes apply live. Open it from the Start rail (gear), the taskbar menu, or the desktop menu. |
| **Window title bars** | Flat Windows 10 style captions and a colored active border, set through Wine's system colors. |
| **File Explorer window** | Windows 10 proportions (taller toolbar and address bar, bigger default window, title "File Explorer"). |

### Honest limits
* **Title bars:** Wine draws window frames itself. Only the colors/flat look can be changed from explorer; real Windows 10 caption buttons would need a visual style (not part of explorer).
* **File Explorer window:** proportions and title only. No ribbon / Quick-access redesign (that is Wine's `explorerframe` + shell code, outside `programs/explorer`).
* **Taskbar:** solid colors (no acrylic transparency), no tray overflow chevron, no jump lists / pinned taskbar apps.
* **Auto-hide** needs the pointer to reach the screen edge; on a touch screen use the reveal bar or turn auto-hide off.

## 1. Build `explorer.exe` on GitHub (about 20-60 minutes, free)

1. Sign in to <https://github.com> and create a **new repository** (any name, e.g. `winlator-explorer`).
2. Put the contents of this folder into the repository **keeping the folder structure**, including the hidden
   `.github/workflows/build-explorer.yml`:
   * **PC browser:** open the new repository, *Add file -> Upload files*, drag the **contents** of this folder in
     (folders work by drag and drop in desktop Chrome/Firefox), then *Commit changes*.
   * **Android (Termux):** `pkg install git`, then
     `git clone https://github.com/YOURNAME/winlator-explorer.git`, copy the unzipped files into that folder
     (include `.github`), then `cd winlator-explorer && git add -A && git commit -m add && git push`
     (GitHub asks for your user name and a personal access token as the password).
   * **Phone browser:** *Add file -> Create new file*, type the path with slashes (for example
     `overlay/programs/explorer/taskbar.c`) and paste the file's text; repeat for each file. The
     `upload` page also accepts a folder in the URL: `https://github.com/YOURNAME/REPO/upload/main/install`.
3. Open the **Actions** tab (click *I understand my workflows, enable them* if asked), choose
   **Build Winlator explorer.exe** on the left, **Run workflow**. Leave the defaults
   (`https://github.com/brunodev85/wine-10.10-custom.git`).
4. When the run is green, open it, scroll to **Artifacts** and download **winlator-explorer**. It contains
   `explorer_x86_64.exe`, `explorer_i386.exe`, `BUILD_INFO.txt` and the install scripts.

What the workflow does: clones Winlator's Wine, checks that its explorer files are the ones this overlay was
written for (it stops with a clear message if not), copies `overlay/programs/explorer/*` over
`programs/explorer`, configures Wine as a cross build (32+64-bit PE), builds only `explorer.exe`, and verifies that
the result carries Wine's builtin signature.

**If the build fails:** open the failed step, copy the red error lines and send them to me. The new code was checked
with a header stand-in and run in a simulated Windows, but could not be compiled against Wine's real headers here, so
a small fix may be needed on the first build.

## 2. Install in Winlator

1. Copy the downloaded files (the two `.exe` files and `install_explorer.bat`) to a folder your container can see
   (for example the folder that is `D:`).
2. Start the container, then **Run -> `install_explorer.bat`**. It replaces `explorer.exe` in
   `C:\windows`, `C:\windows\system32`, `syswow64`, and in Wine's own folders under `Z:\opt\wine` and
   `Z:\opt\installed-wine` (`lib\wine\x86_64-windows` and `i386-windows`). Each original is kept as
   `explorer.exe.orig`; every copy is size-checked and undone if it fails.
3. Close the container completely and start it again.

`install_explorer.bat restore` puts everything back. `status` shows what is installed. `disable` / `enable` switch the
modern UI off / on without touching files.

### Safety net
* **Not a wrapper:** the new file *is* Wine's explorer (same name, same place), built from the same source, so Wine
  loads it exactly like the original.
* **Boot guard:** if the modern UI does not stay up for 5 seconds (crash, hang, container closed), the **next start
  switches it off automatically** and uses the classic taskbar; a note is written to
  `C:\windows\explorer_modern_ui_disabled.txt`. Turn it on again with `install_explorer.bat enable`.
* **Force classic for one run:** set the environment variable `WINE_EXPLORER_CLASSIC=1`.
* If the container will not start at all, see `install/RESCUE.txt` (`restore_explorer.sh` restores from Linux).

## Settings stored in the registry
`HKCU\Software\Wine\Explorer\Shell` (DWORD unless noted): `Enabled`, `TaskbarHeight` (28-96), `TaskbarPosition`
(0 bottom, 1 top), `AutoHide`, `RevealBar`, `RevealThickness` (1-16), `RevealDelay`, `HideDelay` (ms), `ShowTitles`,
`ShowDesktopButton`, `Clock24h`, `ClockSeconds`, `Dark`, `Accent` (0-7), `Win10Frames`, `DesktopIcons`,
`Pinned` (multi-string, one `name<TAB>command<TAB>arguments` per tile).

## What was verified (and what was not)
* Each new file compiles with `-Wall -Wextra -Werror` against a header stand-in written from the Win32 signatures.
* The real new code was run against a simulated Windows (windows, messages, GDI, registry, file system) under
  AddressSanitizer with no errors: taskbar layout, drag-to-reorder, show-desktop, clock, auto-hide + reveal bar,
  Start panel (scan, search, scroll, pin/unpin, launch, power menu), settings window (live apply, save), boot guard.
  Run `tests/run_tests.sh` to repeat it and regenerate the pictures in `tests/`.
* The pictures in `previews/` are drawn by the real code with a stand-in renderer. Wine's GDI has no anti-aliasing
  for shapes and uses its own font substitute, so the real result is a little less smooth. The settings window uses
  standard Windows controls, which the stand-in only approximates.
* **Not done:** compiling against Wine's real headers, running in a real Winlator. Small hunks I added to Wine's own
  `systray.c`, `desktop.c`, `startmenu.c`, `explorer.c` were reviewed by hand and are listed in `CHANGES.diff`.

## Layout
```
.github/workflows/build-explorer.yml   the GitHub build
overlay/programs/explorer/             new + changed Wine files (shellui, taskbar, startpanel, settingswnd + patched originals)
overlay/ORIGINAL_SHA256.txt            hashes of the original files the patches were written against
install/                               install_explorer.bat, restore_explorer.sh, RESCUE.txt
CHANGES.diff                           every change to an existing Wine file
previews/  tests/                      pictures and the test harness
```
The code is under the LGPL like Wine itself.
