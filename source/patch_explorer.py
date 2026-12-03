#!/usr/bin/env python3
"""Applies the modern-UI patches to Wine's programs/explorer files IN PLACE.
usage: patch_explorer.py <wine>/programs/explorer <payload dir with the new files>
Every edit is anchored to exact original text; if an anchor is not found exactly once the script stops and
says which one, so a different Wine revision can never be patched silently."""
import os, shutil, sys

TREE = sys.argv[1]
NEW = sys.argv[2]

def load(name):
    s = open(os.path.join(TREE, name), encoding='utf-8', newline='').read()
    return s.replace('\r\n', '\n')

def save(name, s):
    open(os.path.join(TREE, name), 'w', encoding='utf-8', newline='').write(s)

def rep(s, old, new, count=1):
    n = s.count(old)
    if n != count:
        sys.exit("PATCH ANCHOR ERROR: expected %d occurrence(s), found %d of:\n%s" % (count, n, old[:300]))
    return s.replace(old, new)
# ---------------- systray.c
s = load('systray.c')

s = rep(s, '#include "resource.h"\n', '#include "resource.h"\n#include "shellui.h"\n')

s = rep(s, '''struct taskbar_button
{
    struct list entry;
    HWND        hwnd;
    HWND        button;
    BOOL        active;
    BOOL        visible;
};

static struct list taskbar_buttons''', '''/* struct taskbar_button is declared in shellui.h */
static struct list taskbar_buttons''')

s = rep(s, 'static BOOL no_tray_items; /* hide the systray and all systray icons */\n',
        'static BOOL no_tray_items; /* hide the systray and all systray icons */\nstatic BOOL modern_ui; /* Windows 10 style taskbar (see taskbar.c), classic Wine taskbar otherwise */\n')

s = rep(s, '''    POINT pos;

    if (enable_taskbar)
    {
        pos.x = tray_width - icon_cx * (icon->display + 1);''', '''    POINT pos;

    if (enable_taskbar && modern_ui) return taskbar_modern_icon_pos( icon->display );

    if (enable_taskbar)
    {
        pos.x = tray_width - icon_cx * (icon->display + 1);''')

s = rep(s, '''    if (!enable_taskbar) return;
    if (!IsWindowVisible( tray_window )) return;

    LIST_FOR_EACH_ENTRY( win, &taskbar_buttons, struct taskbar_button, entry )
    {
        if (!win->hwnd)  /* start button */''', '''    if (!enable_taskbar) return;
    if (!IsWindowVisible( tray_window )) return;
    if (modern_ui) { taskbar_modern_sync(); return; }

    LIST_FOR_EACH_ENTRY( win, &taskbar_buttons, struct taskbar_button, entry )
    {
        if (!win->hwnd)  /* start button */''')

s = rep(s, '''    win->hwnd = hwnd;
    win->button = CreateWindowW( WC_BUTTONW, NULL, WS_CHILD | BS_OWNERDRAW,
                                 0, 0, 0, 0, tray_window, (HMENU)hwnd, 0, 0 );
    list_add_tail( &taskbar_buttons, &win->entry );''', '''    win->hwnd = hwnd;
    win->active = FALSE;
    win->visible = FALSE;
    if (modern_ui)
        win->button = taskbar_create_button( tray_window, hwnd, win );
    else
        win->button = CreateWindowW( WC_BUTTONW, NULL, WS_CHILD | BS_OWNERDRAW,
                                     0, 0, 0, 0, tray_window, (HMENU)hwnd, 0, 0 );
    list_add_tail( &taskbar_buttons, &win->entry );''')

s = rep(s, '''    if (!hwnd)  /* start button */
    {
        do_startmenu( tray_window );
        return;
    }''', '''    if (!hwnd)  /* start button */
    {
        if (modern_ui) startpanel_toggle();
        else do_startmenu( tray_window );
        return;
    }''')

s = rep(s, '''        SetWindowPos( tray_window, 0, 0, 0, size.cx, size.cy, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW );
        return;
    }

    hdc = GetDC( 0 );
''', '''        SetWindowPos( tray_window, 0, 0, 0, size.cx, size.cy, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW );
        return;
    }

    if (modern_ui)
    {
        taskbar_modern_show();
        return;
    }

    hdc = GetDC( 0 );
''')

s = rep(s, '''    switch (msg)
    {
    case WM_COPYDATA:
        return handle_incoming((HWND)wparam, (COPYDATASTRUCT *)lparam);
''', '''    switch (msg)
    {
    case WM_ERASEBKGND:
    case WM_PAINT:
    case WM_TIMER:
    case WM_MOUSEMOVE:
    case WM_MOUSELEAVE:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        if (modern_ui) return taskbar_modern_proc( hwnd, msg, wparam, lparam );
        return DefWindowProcW( hwnd, msg, wparam, lparam );

    case WM_SHELL_SETTINGS_CHANGED:
        if (modern_ui)
        {
            struct icon *icon;

            taskbar_modern_apply();
            LIST_FOR_EACH_ENTRY( icon, &icon_list, struct icon, entry )
            {
                POINT pos;
                if (!icon->window || icon->display < 0) continue;
                pos = get_icon_pos( icon );
                SetWindowPos( icon->window, 0, pos.x, pos.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER );
            }
            sync_taskbar_buttons();
        }
        return 0;

    case WM_COPYDATA:
        return handle_incoming((HWND)wparam, (COPYDATASTRUCT *)lparam);
''')

s = rep(s, '''    ExtractIconExA( "shell32.dll", -40, NULL, &start_icon, 1 );
    LoadStringW( NULL, IDS_START_LABEL, start_label, ARRAY_SIZE( start_label ));
''', '''    if (enable_taskbar && shell_ui_modern())
    {
        static const struct taskbar_ops ops = { click_taskbar_button, show_taskbar_contextmenu, NULL, NULL };

        modern_ui = taskbar_modern_init( tray_window, &ops );
        if (!modern_ui) WARN( "the modern taskbar could not be initialized, using the classic taskbar\\n" );
    }

    ExtractIconExA( "shell32.dll", -40, NULL, &start_icon, 1 );
    LoadStringW( NULL, IDS_START_LABEL, start_label, ARRAY_SIZE( start_label ));
''')

s += '''
/* ---- accessors used by the modern taskbar (taskbar.c) ---- */

void tray_get_info( struct tray_info *info )
{
    info->window = tray_window;
    info->icon_cx = icon_cx;
    info->icon_cy = icon_cy;
    info->nb_displayed = nb_displayed;
    info->buttons = &taskbar_buttons;
}

/* ask the taskbar window to re-read the settings and lay itself out again */
void tray_settings_changed(void)
{
    if (tray_window) PostMessageW( tray_window, WM_SHELL_SETTINGS_CHANGED, 0, 0 );
}
'''
save('systray.c', s)
print('patched systray.c')
# ---------------- desktop.c
s = load('desktop.c')

s = rep(s, '#include "explorer_private.h"\n', '#include "explorer_private.h"\n#include "shellui.h"\n')

# --- modern launcher drawing + hover/selection state, right after draw_launchers()
s = rep(s, '''static WCHAR *append_path( const WCHAR *path, const WCHAR *filename, int len_filename )
{''', '''/* ---- modern (Windows 10 style) desktop shortcuts ---- */

static int launcher_hover = -1, launcher_selected = -1;
static BOOL launcher_tracking;

static int launcher_index( const struct launcher *launcher )
{
    unsigned int i;

    if (!launcher) return -1;
    for (i = 0; i < nb_launchers; i++) if (launchers[i] == launcher) return i;
    return -1;
}

static RECT launcher_bounds( unsigned int index )
{
    RECT icon = get_icon_rect( index ), title = get_title_rect( index ), all;

    UnionRect( &all, &icon, &title );
    InflateRect( &all, 6, 6 );
    return all;
}

static void draw_launchers_modern( HDC hdc, RECT update_rect )
{
    unsigned int i;

    for (i = 0; i < nb_launchers; i++)
    {
        RECT dummy, icon = get_icon_rect( i ), title = get_title_rect( i ), all = launcher_bounds( i );

        if (!IntersectRect( &dummy, &all, &update_rect )) continue;
        shell_draw_launcher( hdc, &icon, &title, launchers[i]->icon, launchers[i]->title,
                             (int)i == launcher_selected ? 2 : (int)i == launcher_hover ? 1 : 0 );
    }
}

static void set_launcher_hover( HWND hwnd, int index )
{
    RECT rc;

    if (index == launcher_hover) return;
    if (launcher_hover >= 0 && (unsigned int)launcher_hover < nb_launchers)
    {
        rc = launcher_bounds( launcher_hover );
        InvalidateRect( hwnd, &rc, TRUE );
    }
    launcher_hover = index;
    if (index >= 0)
    {
        rc = launcher_bounds( index );
        InvalidateRect( hwnd, &rc, TRUE );
    }
}

static void set_launcher_selected( HWND hwnd, int index )
{
    RECT rc;

    if (index == launcher_selected) return;
    if (launcher_selected >= 0 && (unsigned int)launcher_selected < nb_launchers)
    {
        rc = launcher_bounds( launcher_selected );
        InvalidateRect( hwnd, &rc, TRUE );
    }
    launcher_selected = index;
    if (index >= 0)
    {
        rc = launcher_bounds( index );
        InvalidateRect( hwnd, &rc, TRUE );
    }
}

static void desktop_context_menu( HWND hwnd, int x, int y )
{
    const struct launcher *launcher = launcher_from_point( x, y );
    HMENU menu = CreatePopupMenu();
    POINT pt;
    UINT cmd;

    if (!menu) return;
    pt.x = x; pt.y = y;
    ClientToScreen( hwnd, &pt );
    if (launcher) AppendMenuW( menu, MF_STRING, 1, L"Open" );
    AppendMenuW( menu, MF_STRING, 2, L"Refresh" );
    AppendMenuW( menu, MF_STRING, 3, L"Taskbar and Start settings" );
    taskbar_menu_begin();
    cmd = TrackPopupMenu( menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL );
    taskbar_menu_end();
    DestroyMenu( menu );
    switch (cmd)
    {
    case 1: ShellExecuteW( NULL, L"open", launcher->path, NULL, NULL, 0 ); break;
    case 2: InvalidateRect( hwnd, NULL, TRUE ); break;
    case 3: shell_settings_window_open( hwnd ); break;
    }
}

static WCHAR *append_path( const WCHAR *path, const WCHAR *filename, int len_filename )
{''')

# --- allow launchers without an icon in the modern UI (they get a letter tile)
s = rep(s, '''    if (launcher->icon && launcher->title)
    {
        launchers[nb_launchers++] = launcher;''', '''    if (launcher->title && (launcher->icon || shell_ui_modern()))
    {
        launchers[nb_launchers++] = launcher;''')

# --- exported helper used by the Start panel
s = rep(s, '''static BOOL add_launcher( const WCHAR *folder, const WCHAR *filename, int len_filename )
{''', '''/* icon of a .lnk file (used by the modern Start panel) */
HICON shell_load_link_icon( const WCHAR *path, BOOL large )
{
    IShellLinkW *link;
    HICON icon;

    if (!(link = load_shelllink( path ))) return NULL;
    icon = extract_icon( link, large );
    IShellLinkW_Release( link );
    return icon;
}

static BOOL add_launcher( const WCHAR *folder, const WCHAR *filename, int len_filename )
{''')

# --- desktop window procedure
s = rep(s, '''    case WM_LBUTTONDBLCLK:
        if (!using_root && !nogui)
        {
            const struct launcher *launcher = launcher_from_point( (short)LOWORD(lp), (short)HIWORD(lp) );
            if (launcher) ShellExecuteW( NULL, L"open", launcher->path, NULL, NULL, 0 );
        }
        return 0;
''', '''    case WM_LBUTTONDBLCLK:
        if (!using_root && !nogui)
        {
            const struct launcher *launcher = NULL;
            if (!shell_ui_modern() || shell_cfg.desktop_icons)
                launcher = launcher_from_point( (short)LOWORD(lp), (short)HIWORD(lp) );
            if (launcher) ShellExecuteW( NULL, L"open", launcher->path, NULL, NULL, 0 );
        }
        return 0;

    case WM_MOUSEMOVE:
        if (!using_root && !nogui && shell_ui_modern() && shell_cfg.desktop_icons)
        {
            if (!launcher_tracking)
            {
                TRACKMOUSEEVENT tme;
                tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = hwnd; tme.dwHoverTime = 0;
                TrackMouseEvent( &tme );
                launcher_tracking = TRUE;
            }
            set_launcher_hover( hwnd, launcher_index( launcher_from_point( (short)LOWORD(lp), (short)HIWORD(lp) ) ));
            return 0;
        }
        break;

    case WM_MOUSELEAVE:
        launcher_tracking = FALSE;
        if (shell_ui_modern()) set_launcher_hover( hwnd, -1 );
        return 0;

    case WM_LBUTTONDOWN:
        if (!using_root && !nogui && shell_ui_modern())
        {
            if (startpanel_visible()) startpanel_hide();
            set_launcher_selected( hwnd, shell_cfg.desktop_icons ?
                                   launcher_index( launcher_from_point( (short)LOWORD(lp), (short)HIWORD(lp) ) ) : -1 );
            return 0;
        }
        break;

    case WM_RBUTTONUP:
        if (!using_root && !nogui && shell_ui_modern())
        {
            desktop_context_menu( hwnd, (short)LOWORD(lp), (short)HIWORD(lp) );
            return 0;
        }
        break;

    case WM_SHELL_DESKTOP_REFRESH:
        InvalidateRect( hwnd, NULL, TRUE );
        return 0;
''')

s = rep(s, '''                PaintDesktop( ps.hdc );
                draw_launchers( ps.hdc, ps.rcPaint );''', '''                PaintDesktop( ps.hdc );
                if (!shell_ui_modern()) draw_launchers( ps.hdc, ps.rcPaint );
                else if (shell_cfg.desktop_icons) draw_launchers_modern( ps.hdc, ps.rcPaint );''')

# --- startup order: safe-mode guard before the taskbar, window style after
s = rep(s, '''        initialize_systray( using_root, enable_shell, show_systray, no_tray_items );
        if (!using_root && enable_launchers) initialize_launchers( hwnd );
''', '''        if (!using_root && enable_shell) shell_ui_init();   /* modern UI unless safe mode kicked in */
        initialize_systray( using_root, enable_shell, show_systray, no_tray_items );
        if (!using_root && enable_launchers) initialize_launchers( hwnd );
        if (shell_ui_modern()) shell_apply_window_style();
''')

save('desktop.c', s)
print('patched desktop.c')
# ---- startmenu.c: export run_dialog / shut_down for the Start panel power menu
s = load('startmenu.c')
s = rep(s, '#include "explorer_private.h"\n', '#include "explorer_private.h"\n#include "shellui.h"\n')
s = rep(s, 'static void run_dialog(void)\n', 'void run_dialog(void)\n')
s = rep(s, 'static void shut_down(HWND hwnd)\n', 'void shut_down(HWND hwnd)\n')
save('startmenu.c', s)
print('patched startmenu.c')

# ---- explorer.c: Windows 10 style proportions for the file window
s = load('explorer.c')
s = rep(s, '#include <commctrl.h>\n', '#include <commctrl.h>\n#include "shellui.h"\n')
s = rep(s, '''    default_height = MulDiv(DEFAULT_HEIGHT, dpiy, USER_DEFAULT_SCREEN_DPI);
''', '''    default_height = MulDiv(DEFAULT_HEIGHT, dpiy, USER_DEFAULT_SCREEN_DPI);
    if (shell_ui_wanted())   /* Windows 10 style proportions: taller toolbar and address bar, bigger window */
    {
        nav_toolbar_height = MulDiv(36, dpiy, USER_DEFAULT_SCREEN_DPI);
        pathbox_height = MulDiv(28, dpiy, USER_DEFAULT_SCREEN_DPI);
        default_width = min(MulDiv(960, dpix, USER_DEFAULT_SCREEN_DPI), GetSystemMetrics(SM_CXSCREEN) - 16);
        default_height = min(MulDiv(600, dpiy, USER_DEFAULT_SCREEN_DPI), GetSystemMetrics(SM_CYSCREEN) - 48);
    }
''')
save('explorer.c', s)
print('patched explorer.c')

# ---- explorer.rc: window title
s = load('explorer.rc')
s = rep(s, 'IDS_EXPLORER_TITLE  "Wine Explorer"', 'IDS_EXPLORER_TITLE  "File Explorer"')
save('explorer.rc', s)
print('patched explorer.rc')

# ---------------- Makefile.in: the new sources
save('Makefile.in', "MODULE    = explorer.exe\nIMPORTS   = rpcrt4 user32 gdi32 advapi32 win32u\nDELAYIMPORTS = comctl32 shell32 oleaut32 ole32 shlwapi\n\nEXTRADLLFLAGS = -mwindows -municode\n\nSOURCES = \\\n\tappbar.c \\\n\tdesktop.c \\\n\texplorer.c \\\n\texplorer.rc \\\n\tsettingswnd.c \\\n\tshellui.c \\\n\tstartmenu.c \\\n\tstartpanel.c \\\n\tsystray.c \\\n\ttaskbar.c\n")
print('wrote Makefile.in')

# ---------------- the new files
for f in ('shellui.c', 'shellui.h', 'taskbar.c', 'startpanel.c', 'settingswnd.c'):
    shutil.copyfile(os.path.join(NEW, f), os.path.join(TREE, f))
    print('added', f)
