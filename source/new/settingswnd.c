/*
 * Settings window for the modern shell UI of Winlator's explorer.exe
 * (taskbar height, position, auto-hide and reveal bar, clock, theme, accent color ...)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <commctrl.h>

#include "wine/debug.h"
#include "shellui.h"

WINE_DEFAULT_DEBUG_CHANNEL(explorer);

#define S(x) shell_scale( x )

enum
{
    ID_TABS = 100,
    ID_HEIGHT, ID_HEIGHT_TXT, ID_POS_BOTTOM, ID_POS_TOP, ID_AUTOHIDE, ID_REVEAL,
    ID_REVEALPX, ID_REVEALPX_TXT, ID_REVEALDELAY, ID_REVEALDELAY_TXT, ID_HIDEDELAY, ID_HIDEDELAY_TXT,
    ID_TITLES, ID_SHOWDESK, ID_CLOCK24, ID_SECONDS,
    ID_DARK, ID_LIGHT, ID_ACCENT, ID_FRAMES, ID_ICONS, ID_ENABLED,
    ID_APPLY, ID_RESET, ID_CLOSE
};

#define MAX_CTL 48

static const WCHAR settings_class[] = L"WineShellSettings";
static HWND settings_wnd, tabs;
static struct { HWND hwnd; int page; } controls[MAX_CTL];
static int control_count;

static HWND add_control( int page, const WCHAR *cls, const WCHAR *text, DWORD style, int x, int y, int w, int h, int id )
{
    HWND hwnd;

    if (control_count >= MAX_CTL) return NULL;
    hwnd = CreateWindowExW( 0, cls, text, WS_CHILD | WS_VISIBLE | style, S( x ), S( y ), S( w ), S( h ),
                            settings_wnd, (HMENU)(UINT_PTR)id, NULL, NULL );
    controls[control_count].hwnd = hwnd;
    controls[control_count].page = page;
    control_count++;
    return hwnd;
}

static HWND label( int page, const WCHAR *text, int x, int y, int w, int id )
{
    return add_control( page, L"STATIC", text, SS_LEFT | SS_NOPREFIX, x, y + 3, w, 18, id );
}

static HWND check( int page, const WCHAR *text, int x, int y, int w, int id )
{
    return add_control( page, L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, 20, id );
}

static HWND radio( int page, const WCHAR *text, int x, int y, int w, int id, BOOL first )
{
    return add_control( page, L"BUTTON", text, BS_AUTORADIOBUTTON | WS_TABSTOP | (first ? WS_GROUP : 0), x, y, w, 20, id );
}

static HWND slider( int page, int x, int y, int w, int id, int lo, int hi, int page_size )
{
    HWND t = add_control( page, TRACKBAR_CLASSW, NULL, TBS_HORZ | TBS_AUTOTICKS | WS_TABSTOP, x, y, w, 26, id );
    if (!t) return NULL;
    SendMessageW( t, TBM_SETRANGE, TRUE, MAKELONG( lo, hi ) );
    SendMessageW( t, TBM_SETPAGESIZE, 0, page_size );
    SendMessageW( t, TBM_SETTICFREQ, page_size, 0 );
    return t;
}

static void set_check( int id, DWORD value )
{
    SendDlgItemMessageW( settings_wnd, id, BM_SETCHECK, value ? BST_CHECKED : BST_UNCHECKED, 0 );
}

static DWORD get_check( int id )
{
    return SendDlgItemMessageW( settings_wnd, id, BM_GETCHECK, 0, 0 ) == BST_CHECKED;
}

static int get_slider( int id )
{
    return (int)SendDlgItemMessageW( settings_wnd, id, TBM_GETPOS, 0, 0 );
}

static void update_value_labels(void)
{
    WCHAR text[96];

    wsprintfW( text, L"Taskbar height: %d px", get_slider( ID_HEIGHT ) );
    SetDlgItemTextW( settings_wnd, ID_HEIGHT_TXT, text );
    wsprintfW( text, L"Reveal bar thickness: %d px", get_slider( ID_REVEALPX ) );
    SetDlgItemTextW( settings_wnd, ID_REVEALPX_TXT, text );
    wsprintfW( text, L"Reveal delay: %d ms", get_slider( ID_REVEALDELAY ) );
    SetDlgItemTextW( settings_wnd, ID_REVEALDELAY_TXT, text );
    wsprintfW( text, L"Hide delay: %d ms", get_slider( ID_HIDEDELAY ) );
    SetDlgItemTextW( settings_wnd, ID_HIDEDELAY_TXT, text );
}

static void controls_from_config(void)
{
    SendDlgItemMessageW( settings_wnd, ID_HEIGHT, TBM_SETPOS, TRUE, shell_cfg.height );
    SendDlgItemMessageW( settings_wnd, ID_REVEALPX, TBM_SETPOS, TRUE, shell_cfg.reveal_px );
    SendDlgItemMessageW( settings_wnd, ID_REVEALDELAY, TBM_SETPOS, TRUE, shell_cfg.reveal_delay );
    SendDlgItemMessageW( settings_wnd, ID_HIDEDELAY, TBM_SETPOS, TRUE, shell_cfg.hide_delay );
    set_check( ID_POS_BOTTOM, !shell_cfg.position );
    set_check( ID_POS_TOP, shell_cfg.position );
    set_check( ID_AUTOHIDE, shell_cfg.autohide );
    set_check( ID_REVEAL, shell_cfg.reveal_bar );
    set_check( ID_TITLES, shell_cfg.show_titles );
    set_check( ID_SHOWDESK, shell_cfg.show_desktop_btn );
    set_check( ID_CLOCK24, shell_cfg.clock_24h );
    set_check( ID_SECONDS, shell_cfg.clock_seconds );
    set_check( ID_DARK, shell_cfg.dark );
    set_check( ID_LIGHT, !shell_cfg.dark );
    SendDlgItemMessageW( settings_wnd, ID_ACCENT, CB_SETCURSEL, shell_cfg.accent, 0 );
    set_check( ID_FRAMES, shell_cfg.win10_frames );
    set_check( ID_ICONS, shell_cfg.desktop_icons );
    set_check( ID_ENABLED, shell_cfg.enabled );
    update_value_labels();
}

static void config_from_controls(void)
{
    LRESULT sel;

    shell_cfg.height          = get_slider( ID_HEIGHT );
    shell_cfg.reveal_px       = get_slider( ID_REVEALPX );
    shell_cfg.reveal_delay    = get_slider( ID_REVEALDELAY );
    shell_cfg.hide_delay      = get_slider( ID_HIDEDELAY );
    shell_cfg.position        = get_check( ID_POS_TOP );
    shell_cfg.autohide        = get_check( ID_AUTOHIDE );
    shell_cfg.reveal_bar      = get_check( ID_REVEAL );
    shell_cfg.show_titles     = get_check( ID_TITLES );
    shell_cfg.show_desktop_btn = get_check( ID_SHOWDESK );
    shell_cfg.clock_24h       = get_check( ID_CLOCK24 );
    shell_cfg.clock_seconds   = get_check( ID_SECONDS );
    shell_cfg.dark            = get_check( ID_DARK );
    shell_cfg.win10_frames    = get_check( ID_FRAMES );
    shell_cfg.desktop_icons   = get_check( ID_ICONS );
    shell_cfg.enabled         = get_check( ID_ENABLED );
    sel = SendDlgItemMessageW( settings_wnd, ID_ACCENT, CB_GETCURSEL, 0, 0 );
    shell_cfg.accent = sel == CB_ERR ? 0 : (DWORD)sel;
}

static void apply_settings(void)
{
    config_from_controls();
    shell_config_save();
    tray_settings_changed();
}

static void show_page( int page )
{
    int i;
    for (i = 0; i < control_count; i++)
        if (controls[i].hwnd) ShowWindow( controls[i].hwnd, controls[i].page == page || controls[i].page < 0 ? SW_SHOW : SW_HIDE );
}

static BOOL CALLBACK set_font_cb( HWND hwnd, LPARAM lp )
{
    SendMessageW( hwnd, WM_SETFONT, (WPARAM)lp, TRUE );
    return TRUE;
}

static void create_controls( int client_w, int client_h )
{
    TCITEMW item;
    int y, p, rh = 30, i, ch = MulDiv( client_h, 96, shell_dpi() );
    WCHAR name[32];

    tabs = CreateWindowExW( 0, WC_TABCONTROLW, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP, S( 8 ), S( 8 ),
                            client_w - S( 16 ), client_h - S( 64 ), settings_wnd, (HMENU)(UINT_PTR)ID_TABS, NULL, NULL );
    memset( &item, 0, sizeof(item) );
    item.mask = TCIF_TEXT;
    item.pszText = (WCHAR *)L"Taskbar";
    SendMessageW( tabs, TCM_INSERTITEMW, 0, (LPARAM)&item );
    item.pszText = (WCHAR *)L"Appearance";
    SendMessageW( tabs, TCM_INSERTITEMW, 1, (LPARAM)&item );

    /* page 0: taskbar */
    p = 0; y = 44;
    label( p, L"Taskbar height", 24, y, 200, ID_HEIGHT_TXT );
    slider( p, 230, y - 2, 210, ID_HEIGHT, 28, 80, 4 );                               y += rh;
    label( p, L"Position on screen", 24, y, 200, 0 );
    radio( p, L"Bottom", 230, y, 100, ID_POS_BOTTOM, TRUE );
    radio( p, L"Top", 340, y, 100, ID_POS_TOP, FALSE );                                y += rh;
    check( p, L"Automatically hide the taskbar", 24, y, 400, ID_AUTOHIDE );           y += rh - 4;
    check( p, L"Show the reveal bar (thin line) while the taskbar is hidden", 24, y, 416, ID_REVEAL ); y += rh - 4;
    label( p, L"Reveal bar thickness", 24, y, 200, ID_REVEALPX_TXT );
    slider( p, 230, y - 2, 210, ID_REVEALPX, 1, 12, 1 );                              y += rh;
    label( p, L"Reveal delay", 24, y, 200, ID_REVEALDELAY_TXT );
    slider( p, 230, y - 2, 210, ID_REVEALDELAY, 0, 1500, 150 );                       y += rh;
    label( p, L"Hide delay", 24, y, 200, ID_HIDEDELAY_TXT );
    slider( p, 230, y - 2, 210, ID_HIDEDELAY, 0, 3000, 300 );                         y += rh;
    check( p, L"Show window titles on taskbar buttons", 24, y, 416, ID_TITLES );      y += rh - 6;
    check( p, L"Show the \"show desktop\" button", 24, y, 416, ID_SHOWDESK );         y += rh - 6;
    check( p, L"24-hour clock", 24, y, 200, ID_CLOCK24 );
    check( p, L"Show seconds", 230, y, 200, ID_SECONDS );

    /* page 1: appearance */
    p = 1; y = 44;
    label( p, L"Theme", 24, y, 200, 0 );
    radio( p, L"Dark", 230, y, 100, ID_DARK, TRUE );
    radio( p, L"Light", 340, y, 100, ID_LIGHT, FALSE );                                y += rh;
    label( p, L"Accent color", 24, y, 200, 0 );
    add_control( p, L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 230, y - 2, 210, 200, ID_ACCENT );
    for (i = 0; i < shell_accent_count(); i++)
    {
        lstrcpynW( name, shell_accent_name( i ), ARRAY_SIZE(name) );
        SendDlgItemMessageW( settings_wnd, ID_ACCENT, CB_ADDSTRING, 0, (LPARAM)name );
    }
    y += rh;
    check( p, L"Windows 10 style window title bars (flat, colored border)", 24, y, 416, ID_FRAMES ); y += rh - 4;
    check( p, L"Show shortcuts on the desktop", 24, y, 416, ID_ICONS );                y += rh + 8;
    check( p, L"Use the modern shell (needs a restart to switch back to the classic taskbar)", 24, y, 416, ID_ENABLED );
    SetWindowPos( controls[control_count - 1].hwnd, NULL, 0, 0, S( 416 ), S( 40 ), SWP_NOMOVE | SWP_NOZORDER );
    SendDlgItemMessageW( settings_wnd, ID_ENABLED, BM_SETSTYLE, BS_AUTOCHECKBOX | BS_MULTILINE, TRUE );

    /* buttons: always visible (page -1) */
    add_control( -1, L"BUTTON", L"Apply", BS_PUSHBUTTON | BS_DEFPUSHBUTTON | WS_TABSTOP, 140, ch - 44, 100, 28, ID_APPLY );
    add_control( -1, L"BUTTON", L"Reset", BS_PUSHBUTTON | WS_TABSTOP, 250, ch - 44, 100, 28, ID_RESET );
    add_control( -1, L"BUTTON", L"Close", BS_PUSHBUTTON | WS_TABSTOP, 360, ch - 44, 100, 28, ID_CLOSE );

    EnumChildWindows( settings_wnd, set_font_cb, (LPARAM)shell_font( S( 12 ), FALSE ) );
    controls_from_config();
    show_page( 0 );
}

static LRESULT CALLBACK settings_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_COMMAND:
        switch (LOWORD( wp ))
        {
        case ID_APPLY: apply_settings(); return 0;
        case ID_RESET:
            {
                DWORD keep = shell_cfg.enabled;
                shell_config_defaults( &shell_cfg );
                shell_cfg.enabled = keep;
                controls_from_config();
                apply_settings();
                return 0;
            }
        case ID_CLOSE: DestroyWindow( hwnd ); return 0;
        case ID_POS_BOTTOM: case ID_POS_TOP: case ID_AUTOHIDE: case ID_REVEAL: case ID_TITLES: case ID_SHOWDESK:
        case ID_CLOCK24: case ID_SECONDS: case ID_DARK: case ID_LIGHT: case ID_FRAMES: case ID_ICONS:
            if (HIWORD( wp ) == BN_CLICKED) apply_settings();      /* live preview */
            return 0;
        case ID_ACCENT:
            if (HIWORD( wp ) == CBN_SELCHANGE) apply_settings();
            return 0;
        }
        break;

    case WM_HSCROLL:
        update_value_labels();
        if (LOWORD( wp ) == TB_ENDTRACK || LOWORD( wp ) == TB_THUMBPOSITION || LOWORD( wp ) == TB_PAGEUP ||
            LOWORD( wp ) == TB_PAGEDOWN || LOWORD( wp ) == TB_LINEUP || LOWORD( wp ) == TB_LINEDOWN)
            apply_settings();
        return 0;

    case WM_NOTIFY:
        if (((NMHDR *)lp)->idFrom == ID_TABS && ((NMHDR *)lp)->code == TCN_SELCHANGE)
            show_page( (int)SendMessageW( tabs, TCM_GETCURSEL, 0, 0 ) );
        return 0;

    case WM_CLOSE:
        DestroyWindow( hwnd );
        return 0;

    case WM_DESTROY:
        settings_wnd = NULL;
        tabs = NULL;
        control_count = 0;
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

void shell_settings_window_open( HWND owner )
{
    WNDCLASSW cls;
    INITCOMMONCONTROLSEX icc;
    RECT rc;
    int w = S( 480 ), h = S( 468 ), sw = GetSystemMetrics( SM_CXSCREEN ), sh = GetSystemMetrics( SM_CYSCREEN );
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

    (void)owner;   /* never owned: an owned window would be hidden together with an auto-hidden taskbar */

    if (settings_wnd)
    {
        ShowWindow( settings_wnd, SW_RESTORE );
        SetForegroundWindow( settings_wnd );
        return;
    }
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES | ICC_TAB_CLASSES;
    InitCommonControlsEx( &icc );

    memset( &cls, 0, sizeof(cls) );
    cls.lpfnWndProc   = settings_proc;
    cls.hCursor       = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = settings_class;
    if (!RegisterClassW( &cls ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;

    shell_config_load();
    SetRect( &rc, 0, 0, w, min( h, sh - S( 90 ) ) );
    AdjustWindowRectEx( &rc, style, FALSE, WS_EX_TOOLWINDOW );
    settings_wnd = CreateWindowExW( WS_EX_TOOLWINDOW, settings_class, L"Taskbar and Start settings", style,
                                    (sw - (rc.right - rc.left)) / 2, max( 0, (sh - (rc.bottom - rc.top)) / 3 ),
                                    rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, NULL, NULL );
    if (!settings_wnd) return;
    GetClientRect( settings_wnd, &rc );
    create_controls( rc.right, rc.bottom );
    ShowWindow( settings_wnd, SW_SHOW );
    SetForegroundWindow( settings_wnd );
}
