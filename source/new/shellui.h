/*
 * Modern (Windows 10 style) shell UI for Winlator's explorer.exe
 * Shared declarations. Include after <windows.h>.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#ifndef __WINE_EXPLORER_SHELLUI_H
#define __WINE_EXPLORER_SHELLUI_H

#include "wine/list.h"

#define SHELL_REG_KEY L"Software\\Wine\\Explorer\\Shell"

/* messages sent to the taskbar window */
#define WM_SHELL_SETTINGS_CHANGED  (WM_USER + 2)
/* messages sent to the desktop window */
#define WM_SHELL_DESKTOP_REFRESH   (WM_USER + 10)

struct shell_config
{
    DWORD enabled;          /* modern UI enabled at all (auto-cleared by the safe-mode guard) */
    DWORD height;           /* taskbar height in pixels */
    DWORD position;         /* 0 = bottom, 1 = top */
    DWORD autohide;         /* hide the taskbar until the pointer touches the screen edge */
    DWORD reveal_bar;       /* draw a thin "reveal bar" at the edge while the taskbar is hidden */
    DWORD reveal_px;        /* thickness of the reveal bar / reveal zone */
    DWORD reveal_delay;     /* ms the pointer must stay at the edge before the taskbar shows */
    DWORD hide_delay;       /* ms the pointer must stay away before the taskbar hides */
    DWORD show_titles;      /* show window titles on taskbar buttons */
    DWORD show_desktop_btn; /* thin "show desktop" button at the right end */
    DWORD clock_24h;
    DWORD clock_seconds;
    DWORD dark;             /* 1 dark theme, 0 light theme */
    DWORD accent;           /* accent color index, see shell_accent_count() */
    DWORD win10_frames;     /* flat Windows 10 style window title bars */
    DWORD desktop_icons;    /* show desktop shortcuts */
};

extern struct shell_config shell_cfg;

enum shell_color
{
    SHC_BAR, SHC_BAR_HOVER, SHC_BAR_ACTIVE, SHC_BAR_TEXT, SHC_BAR_SUBTEXT, SHC_BAR_BORDER,
    SHC_PANEL, SHC_PANEL_RAIL, SHC_PANEL_HOVER, SHC_PANEL_TEXT, SHC_PANEL_SUBTEXT,
    SHC_PANEL_BORDER, SHC_EDIT, SHC_ACCENT, SHC_ACCENT_DARK, SHC_DESKTOP
};

/* shellui.c */
void     shell_config_defaults( struct shell_config *cfg );
void     shell_config_load(void);
void     shell_config_save(void);
BOOL     shell_ui_wanted(void);          /* settings say modern UI is on (no safe-mode bookkeeping) */
BOOL     shell_ui_init(void);            /* desktop process: decide modern vs classic (safe-mode guard) */
BOOL     shell_ui_modern(void);
void     shell_ui_boot_ok(void);         /* the new UI stayed up long enough: clear the boot guard */
int      shell_accent_count(void);
const WCHAR *shell_accent_name( int index );
COLORREF shell_color( enum shell_color id );
COLORREF shell_mix( COLORREF a, COLORREF b, int percent_b );
HFONT    shell_font( int px, BOOL bold );
void     shell_round_rect( HDC hdc, const RECT *rc, int radius, COLORREF fill, COLORREF border );
void     shell_draw_text( HDC hdc, const RECT *rc, const WCHAR *text, COLORREF color, HFONT font, UINT flags );
void     shell_draw_letter_tile( HDC hdc, const RECT *rc, const WCHAR *name, int radius );
void     shell_draw_app_icon( HDC hdc, const RECT *rc, HICON icon, const WCHAR *name );
void     shell_draw_launcher( HDC hdc, const RECT *icon_rc, const RECT *title_rc, HICON icon, const WCHAR *title, int state );
HICON    shell_window_icon( HWND hwnd );
void     shell_apply_window_style(void);
int      shell_dpi(void);
int      shell_scale( int px );

/* desktop.c */
HICON    shell_load_link_icon( const WCHAR *path, BOOL large );

/* startmenu.c */
void     run_dialog(void);
void     shut_down( HWND hwnd );

/* systray.c */
struct taskbar_button
{
    struct list entry;
    HWND        hwnd;     /* application window, NULL for the start button */
    HWND        button;   /* the button window on the taskbar */
    BOOL        active;
    BOOL        visible;
};

struct tray_info
{
    HWND         window;
    int          icon_cx, icon_cy;
    unsigned int nb_displayed;
    struct list *buttons;
};

void     tray_get_info( struct tray_info *info );
void     tray_settings_changed(void);

/* taskbar.c */
struct taskbar_ops
{
    void (*click)( HWND button );
    void (*context)( HWND button, LPARAM screen_pos );
    void (*reorder)( HWND button, int cursor_x );
    void (*drag_end)( HWND button );
};

BOOL     taskbar_modern_init( HWND tray, const struct taskbar_ops *ops );
void     taskbar_modern_show(void);
void     taskbar_modern_sync(void);
POINT    taskbar_modern_icon_pos( int display );
LRESULT  taskbar_modern_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp );
HWND     taskbar_create_button( HWND parent, HWND target, void *owner );
void     taskbar_modern_apply(void);
BOOL     taskbar_get_rect( RECT *rc );   /* current on-screen rectangle of the (shown) taskbar */
int      taskbar_modern_height(void);
void     taskbar_menu_begin(void);
void     taskbar_menu_end(void);

/* startpanel.c */
void     startpanel_toggle(void);
void     startpanel_hide(void);
BOOL     startpanel_visible(void);
void     startpanel_refresh(void);

/* settingswnd.c */
void     shell_settings_window_open( HWND owner );

#endif /* __WINE_EXPLORER_SHELLUI_H */
