/*
 * Modern (Windows 10 style) taskbar for Winlator's explorer.exe
 *
 * The taskbar window itself (Shell_TrayWnd), the tray icon protocol and the list of running
 * windows stay in systray.c. This file draws the bar, owns the task buttons (icon + title,
 * drag to reorder), the clock, the "show desktop" button and the auto-hide logic.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>

#include "wine/debug.h"
#include "wine/list.h"
#include "shellui.h"

WINE_DEFAULT_DEBUG_CHANNEL(explorer);

#define TIMER_CLOCK     20
#define TIMER_AUTOHIDE  21
#define TIMER_BOOT      22
#define AUTOHIDE_TICK   100
#define BOOT_OK_MS      5000

#define LP_X(lp) ((int)(short)LOWORD(lp))
#define LP_Y(lp) ((int)(short)HIWORD(lp))

static const WCHAR taskbtn_class[] = L"WineTaskButton";
static const WCHAR reveal_class[]  = L"WineTaskReveal";

static HWND tray;
static HWND reveal_wnd;
static const struct taskbar_ops *ops;
static int bar_w, bar_h, start_w, clock_w, showdesk_w;
static BOOL bar_hidden;
static int reveal_ticks, hide_ticks, menu_depth;
static BOOL showdesk_hover, desktop_shown;
static HWND drag_button;
static WCHAR clock_time[32], clock_date[32];
static HWND shown_hidden[64];
static int shown_hidden_count;

struct btn_data
{
    struct taskbar_button *owner;
    BOOL  hover, pressed, dragging, tracking;
    int   grab_dx;
    POINT down;
};

/* ---------------------------------------------------------------- metrics */

static int clock_time_px(void) { return max( 11, min( 16, bar_h * 32 / 100 ) ); }
static int clock_date_px(void) { return max( 10, min( 14, bar_h * 27 / 100 ) ); }

static void compute_metrics(void)
{
    HDC hdc;
    HFONT old;
    SIZE s1 = {0, 0}, s2 = {0, 0};
    const WCHAR *sample = shell_cfg.clock_24h ? (shell_cfg.clock_seconds ? L"88:88:88" : L"88:88")
                                               : (shell_cfg.clock_seconds ? L"88:88:88 PM" : L"88:88 PM");

    bar_w = GetSystemMetrics( SM_CXSCREEN );
    bar_h = shell_cfg.height;
    start_w = max( bar_h * 6 / 5, 40 );
    showdesk_w = shell_cfg.show_desktop_btn ? max( 10, shell_scale( 10 ) ) : 0;

    if ((hdc = GetDC( NULL )))
    {
        old = SelectObject( hdc, shell_font( clock_time_px(), TRUE ) );
        GetTextExtentPoint32W( hdc, sample, lstrlenW( sample ), &s1 );
        SelectObject( hdc, shell_font( clock_date_px(), FALSE ) );
        GetTextExtentPoint32W( hdc, L"88/88/8888", 10, &s2 );
        SelectObject( hdc, old );
        ReleaseDC( NULL, hdc );
    }
    clock_w = max( s1.cx, s2.cx ) + 22;
}

static BOOL update_clock(void)
{
    SYSTEMTIME st;
    WCHAR t[32], d[32];
    DWORD flags = 0;
    BOOL changed;

    if (!shell_cfg.clock_seconds) flags |= TIME_NOSECONDS;
    if (shell_cfg.clock_24h) flags |= TIME_FORCE24HOURFORMAT | TIME_NOTIMEMARKER;
    GetLocalTime( &st );
    if (!GetTimeFormatW( LOCALE_USER_DEFAULT, flags, &st, NULL, t, ARRAY_SIZE(t) )) t[0] = 0;
    if (!GetDateFormatW( LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, d, ARRAY_SIZE(d) )) d[0] = 0;
    changed = lstrcmpW( t, clock_time ) || lstrcmpW( d, clock_date );
    lstrcpyW( clock_time, t );
    lstrcpyW( clock_date, d );
    return changed;
}

static void clock_rect( RECT *rc )   { SetRect( rc, bar_w - showdesk_w - clock_w, 0, bar_w - showdesk_w, bar_h ); }
static void showdesk_rect( RECT *rc ) { SetRect( rc, bar_w - showdesk_w, 0, bar_w, bar_h ); }

int taskbar_modern_height(void) { return bar_h; }
void taskbar_menu_begin(void) { menu_depth++; }
void taskbar_menu_end(void) { if (menu_depth > 0) menu_depth--; }

POINT taskbar_modern_icon_pos( int display )
{
    struct tray_info ti;
    POINT pos;

    tray_get_info( &ti );
    pos.x = bar_w - showdesk_w - clock_w - ti.icon_cx * (display + 1) - 4;
    pos.y = (bar_h - ti.icon_cy) / 2;
    return pos;
}

BOOL taskbar_get_rect( RECT *rc )
{
    int sh = GetSystemMetrics( SM_CYSCREEN );

    if (!bar_h) return FALSE;
    SetRect( rc, 0, shell_cfg.position ? 0 : sh - bar_h, GetSystemMetrics( SM_CXSCREEN ),
             shell_cfg.position ? bar_h : sh );
    return TRUE;
}

/* ------------------------------------------------------------ show desktop */

static BOOL CALLBACK collect_windows( HWND hwnd, LPARAM lparam )
{
    LONG style;

    if (hwnd == tray || hwnd == reveal_wnd) return TRUE;
    if (!IsWindowVisible( hwnd ) || IsIconic( hwnd )) return TRUE;
    if (GetWindow( hwnd, GW_OWNER )) return TRUE;
    if (GetWindowLongW( hwnd, GWL_EXSTYLE ) & WS_EX_TOOLWINDOW) return TRUE;
    style = GetWindowLongW( hwnd, GWL_STYLE );
    if (!(style & WS_MINIMIZEBOX)) return TRUE;
    if (shown_hidden_count < (int)ARRAY_SIZE(shown_hidden)) shown_hidden[shown_hidden_count++] = hwnd;
    return TRUE;
}

static void toggle_show_desktop(void)
{
    int i;

    if (!desktop_shown)
    {
        shown_hidden_count = 0;
        EnumWindows( collect_windows, 0 );
        for (i = 0; i < shown_hidden_count; i++) ShowWindowAsync( shown_hidden[i], SW_MINIMIZE );
        desktop_shown = shown_hidden_count > 0;
    }
    else
    {
        for (i = shown_hidden_count - 1; i >= 0; i--)
            if (IsWindow( shown_hidden[i] )) ShowWindowAsync( shown_hidden[i], SW_RESTORE );
        shown_hidden_count = 0;
        desktop_shown = FALSE;
    }
}

/* ------------------------------------------------------------- task buttons */

static BOOL in_rect_client( HWND hwnd, int x, int y )
{
    RECT rc;
    GetClientRect( hwnd, &rc );
    return x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom;
}

static void draw_start_logo( HDC hdc, const RECT *rc, COLORREF color )
{
    int s = max( 10, min( 18, bar_h * 30 / 100 ) ), gap = 2, q = (s - gap) / 2;
    int x = (rc->left + rc->right - (q * 2 + gap)) / 2, y = (rc->top + rc->bottom - (q * 2 + gap)) / 2;
    HBRUSH brush = CreateSolidBrush( color );
    RECT r;

    SetRect( &r, x, y, x + q, y + q );                       FillRect( hdc, &r, brush );
    SetRect( &r, x + q + gap, y, x + 2 * q + gap, y + q );   FillRect( hdc, &r, brush );
    SetRect( &r, x, y + q + gap, x + q, y + 2 * q + gap );   FillRect( hdc, &r, brush );
    SetRect( &r, x + q + gap, y + q + gap, x + 2 * q + gap, y + 2 * q + gap ); FillRect( hdc, &r, brush );
    DeleteObject( brush );
}

static void paint_button( HWND hwnd, struct btn_data *b )
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint( hwnd, &ps ), mem;
    HBITMAP bmp, old_bmp;
    RECT rc, r;
    HBRUSH brush;
    BOOL start = !b->owner->hwnd;
    BOOL active = start ? startpanel_visible() : b->owner->active;
    COLORREF bg;
    int w, h, icon_px;

    GetClientRect( hwnd, &rc );
    w = rc.right; h = rc.bottom;
    mem = CreateCompatibleDC( hdc );
    bmp = CreateCompatibleBitmap( hdc, max( w, 1 ), max( h, 1 ) );
    old_bmp = SelectObject( mem, bmp );

    bg = (b->pressed && b->hover) ? shell_color( SHC_BAR_ACTIVE )
       : b->hover ? shell_color( SHC_BAR_HOVER )
       : active ? shell_color( SHC_BAR_ACTIVE ) : shell_color( SHC_BAR );
    brush = CreateSolidBrush( bg );
    FillRect( mem, &rc, brush );
    DeleteObject( brush );

    if (start)
    {
        draw_start_logo( mem, &rc, active || b->hover ? shell_color( SHC_ACCENT ) : shell_color( SHC_BAR_TEXT ) );
    }
    else
    {
        WCHAR title[128];
        BOOL show_title;
        int pad;

        icon_px = max( 16, min( 32, h * 50 / 100 ) );
        title[0] = 0;
        GetWindowTextW( b->owner->hwnd, title, ARRAY_SIZE(title) );
        show_title = shell_cfg.show_titles && w >= icon_px + 76;
        pad = show_title ? 10 : (w - icon_px) / 2;
        SetRect( &r, rc.left + pad, (h - icon_px) / 2, rc.left + pad + icon_px, (h - icon_px) / 2 + icon_px );
        shell_draw_app_icon( mem, &r, shell_window_icon( b->owner->hwnd ), title );
        if (show_title)
        {
            SetRect( &r, r.right + 8, 0, w - 8, h );
            shell_draw_text( mem, &r, title, shell_color( SHC_BAR_TEXT ), shell_font( 12, FALSE ),
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
        }
        /* running indicator */
        if (active)
            SetRect( &r, rc.left + 6, h - 3, rc.right - 6, h );
        else
            SetRect( &r, (rc.left + rc.right) / 2 - 7, h - 2, (rc.left + rc.right) / 2 + 7, h );
        brush = CreateSolidBrush( active ? shell_color( SHC_ACCENT ) : shell_color( SHC_BAR_SUBTEXT ) );
        FillRect( mem, &r, brush );
        DeleteObject( brush );
    }
    BitBlt( hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY );
    SelectObject( mem, old_bmp );
    DeleteObject( bmp );
    DeleteDC( mem );
    EndPaint( hwnd, &ps );
}

static void reorder_buttons( HWND dragged, int cursor_x )
{
    struct tray_info ti;
    struct taskbar_button *win, *self = NULL, *before = NULL;

    tray_get_info( &ti );
    LIST_FOR_EACH_ENTRY( win, ti.buttons, struct taskbar_button, entry )
        if (win->button == dragged) self = win;
    if (!self || !self->hwnd) return;

    LIST_FOR_EACH_ENTRY( win, ti.buttons, struct taskbar_button, entry )
    {
        RECT r;
        if (win == self || !win->hwnd || !win->visible) continue;
        GetWindowRect( win->button, &r );
        MapWindowPoints( NULL, tray, (POINT *)&r, 2 );
        if (cursor_x < (r.left + r.right) / 2) { before = win; break; }
    }
    if (before == self) return;
    if (before && list_next( ti.buttons, &self->entry ) == &before->entry) return;   /* already in place */
    list_remove( &self->entry );
    if (before) list_add_before( &before->entry, &self->entry );
    else list_add_tail( ti.buttons, &self->entry );
    taskbar_modern_sync();
}

static LRESULT CALLBACK taskbtn_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    struct btn_data *b = (struct btn_data *)GetWindowLongPtrW( hwnd, GWLP_USERDATA );

    switch (msg)
    {
    case WM_NCCREATE:
        if (!(b = calloc( 1, sizeof(*b) ))) return FALSE;
        b->owner = ((CREATESTRUCTW *)lp)->lpCreateParams;
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)b );
        return TRUE;

    case WM_NCDESTROY:
        if (drag_button == hwnd) drag_button = NULL;
        free( b );
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
        break;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_PAINT:
        if (b && b->owner) paint_button( hwnd, b );
        else ValidateRect( hwnd, NULL );
        return 0;

    case WM_MOUSEMOVE:
        if (!b) break;
        if (!b->tracking)
        {
            TRACKMOUSEEVENT tme;
            tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = hwnd; tme.dwHoverTime = 0;
            TrackMouseEvent( &tme );
            b->tracking = TRUE;
        }
        if (!b->hover) { b->hover = TRUE; InvalidateRect( hwnd, NULL, FALSE ); }
        if (b->pressed && b->owner && b->owner->hwnd)
        {
            POINT pt;
            if (!b->dragging && abs( LP_X(lp) - b->down.x ) > max( 6, GetSystemMetrics( SM_CXDRAG ) ))
            {
                b->dragging = TRUE;
                drag_button = hwnd;
                SetWindowPos( hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
            }
            if (b->dragging)
            {
                RECT me;
                int left;
                GetCursorPos( &pt );
                ScreenToClient( tray, &pt );
                GetWindowRect( hwnd, &me );
                left = pt.x - b->grab_dx;
                left = max( left, start_w );
                left = min( left, bar_w - showdesk_w - clock_w - (me.right - me.left) );
                SetWindowPos( hwnd, NULL, left, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
                reorder_buttons( hwnd, pt.x );
            }
        }
        return 0;

    case WM_MOUSELEAVE:
        if (b) { b->hover = FALSE; b->tracking = FALSE; InvalidateRect( hwnd, NULL, FALSE ); }
        return 0;

    case WM_LBUTTONDOWN:
        if (!b) break;
        b->pressed = TRUE;
        b->dragging = FALSE;
        b->down.x = LP_X(lp);
        b->down.y = LP_Y(lp);
        b->grab_dx = LP_X(lp);
        SetCapture( hwnd );
        InvalidateRect( hwnd, NULL, FALSE );
        return 0;

    case WM_LBUTTONUP:
        if (!b) break;
        if (GetCapture() == hwnd) ReleaseCapture();
        if (b->pressed)
        {
            BOOL was_drag = b->dragging, inside = in_rect_client( hwnd, LP_X(lp), LP_Y(lp) );
            b->pressed = FALSE;
            b->dragging = FALSE;
            if (drag_button == hwnd) drag_button = NULL;
            if (was_drag)
            {
                if (ops && ops->drag_end) ops->drag_end( hwnd );
                taskbar_modern_sync();
            }
            else if (inside && ops && ops->click) ops->click( hwnd );
            InvalidateRect( hwnd, NULL, FALSE );
        }
        return 0;

    case WM_CAPTURECHANGED:
        if (b && b->pressed)
        {
            b->pressed = FALSE;
            if (b->dragging) { b->dragging = FALSE; if (drag_button == hwnd) drag_button = NULL; taskbar_modern_sync(); }
            InvalidateRect( hwnd, NULL, FALSE );
        }
        return 0;

    case WM_RBUTTONUP:
        if (ops && ops->context)
        {
            POINT pt;
            pt.x = LP_X(lp); pt.y = LP_Y(lp);
            ClientToScreen( hwnd, &pt );
            ops->context( hwnd, MAKELPARAM( pt.x, pt.y ) );
        }
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

HWND taskbar_create_button( HWND parent, HWND target, void *owner )
{
    return CreateWindowW( taskbtn_class, NULL, WS_CHILD, 0, 0, 0, 0, parent, (HMENU)target,
                          NULL, owner );
}

/* update the position of all task buttons */
void taskbar_modern_sync(void)
{
    struct tray_info ti;
    struct taskbar_button *win;
    HWND foreground;
    int pos = 0, count = 0, right, width, def_width;

    if (!tray || !bar_h || !IsWindowVisible( tray )) return;
    tray_get_info( &ti );
    foreground = GetAncestor( GetForegroundWindow(), GA_ROOTOWNER );
    right = bar_w - showdesk_w - clock_w - (int)ti.nb_displayed * ti.icon_cx - 8;
    def_width = shell_cfg.show_titles ? max( 150, bar_h * 4 ) : bar_h + 8;

    LIST_FOR_EACH_ENTRY( win, ti.buttons, struct taskbar_button, entry )
    {
        if (!win->hwnd)  /* start button */
        {
            SetWindowPos( win->button, 0, 0, 0, start_w, bar_h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW );
            InvalidateRect( win->button, NULL, FALSE );
            pos = start_w + 4;
            continue;
        }
        win->active = (win->hwnd == foreground);
        win->visible = IsWindowVisible( win->hwnd ) && !GetWindow( win->hwnd, GW_OWNER );
        if (win->visible) count++;
    }

    width = def_width;
    if (count && count * (width + 2) > right - pos) width = max( bar_h, (right - pos) / count - 2 );

    LIST_FOR_EACH_ENTRY( win, ti.buttons, struct taskbar_button, entry )
    {
        if (!win->hwnd) continue;
        if (win->visible && right - pos >= width)
        {
            if (win->button != drag_button)
                SetWindowPos( win->button, 0, pos, 0, width, bar_h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW );
            InvalidateRect( win->button, NULL, FALSE );
            pos += width + 2;
        }
        else SetWindowPos( win->button, 0, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW );
    }
}

/* ---------------------------------------------------------------- reveal bar */

static void update_reveal(void)
{
    int sh = GetSystemMetrics( SM_CYSCREEN ), px = max( 1, (int)shell_cfg.reveal_px );

    if (!reveal_wnd) return;
    if (shell_cfg.autohide && bar_hidden && shell_cfg.reveal_bar)
    {
        SetWindowPos( reveal_wnd, HWND_TOPMOST, 0, shell_cfg.position ? 0 : sh - px, bar_w, px,
                      SWP_NOACTIVATE | SWP_SHOWWINDOW );
        InvalidateRect( reveal_wnd, NULL, TRUE );
    }
    else ShowWindow( reveal_wnd, SW_HIDE );
}

static LRESULT CALLBACK reveal_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint( hwnd, &ps );
            RECT rc;
            HBRUSH brush = CreateSolidBrush( shell_color( SHC_ACCENT ) );
            GetClientRect( hwnd, &rc );
            FillRect( hdc, &rc, brush );
            DeleteObject( brush );
            EndPaint( hwnd, &ps );
            return 0;
        }
    case WM_MOUSEMOVE:
        reveal_ticks = (int)shell_cfg.reveal_delay;   /* touching the bar itself reveals at once */
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

/* Wine reserves the work area when the desktop is created, so keep it in step with the taskbar:
 * full screen while auto-hide is on, screen minus the bar otherwise. */
static void update_work_area(void)
{
    RECT wa;
    int sw = GetSystemMetrics( SM_CXSCREEN ), sh = GetSystemMetrics( SM_CYSCREEN );

    SetRect( &wa, 0, 0, sw, sh );
    if (!shell_cfg.autohide)
    {
        if (shell_cfg.position) wa.top = bar_h;
        else wa.bottom = sh - bar_h;
    }
    SystemParametersInfoW( SPI_SETWORKAREA, 0, &wa, SPIF_SENDCHANGE );
}

static void hide_bar(void)
{
    bar_hidden = TRUE;
    hide_ticks = 0;
    SetWindowPos( tray, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW );
    update_work_area();
    update_reveal();
}

static void show_bar(void)
{
    int sh = GetSystemMetrics( SM_CYSCREEN );

    bar_hidden = FALSE;
    reveal_ticks = 0;
    hide_ticks = 0;
    SetWindowPos( tray, shell_cfg.autohide ? HWND_TOPMOST : HWND_NOTOPMOST, 0, shell_cfg.position ? 0 : sh - bar_h,
                  bar_w, bar_h, SWP_NOACTIVATE | SWP_SHOWWINDOW );
    update_work_area();
    update_reveal();
    taskbar_modern_sync();
    InvalidateRect( tray, NULL, TRUE );
}

static void autohide_tick(void)
{
    POINT pt;
    RECT bar;
    int sh = GetSystemMetrics( SM_CYSCREEN ), zone = max( 2, (int)shell_cfg.reveal_px );

    if (!shell_cfg.autohide)
    {
        if (bar_hidden) show_bar();
        return;
    }
    if (!GetCursorPos( &pt )) return;

    if (bar_hidden)
    {
        BOOL at_edge = shell_cfg.position ? pt.y < zone : pt.y >= sh - zone;
        if (at_edge)
        {
            reveal_ticks += AUTOHIDE_TICK;
            if (reveal_ticks >= (int)shell_cfg.reveal_delay) show_bar();
        }
        else reveal_ticks = 0;
    }
    else
    {
        BOOL inside;
        GetWindowRect( tray, &bar );
        inside = PtInRect( &bar, pt ) || menu_depth > 0 || startpanel_visible();
        if (inside) hide_ticks = 0;
        else
        {
            hide_ticks += AUTOHIDE_TICK;
            if (hide_ticks >= (int)shell_cfg.hide_delay) hide_bar();
        }
    }
}

/* ------------------------------------------------------------------ the bar */

static void paint_bar( HWND hwnd )
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint( hwnd, &ps ), mem;
    HBITMAP bmp, old_bmp;
    RECT rc, r;
    HBRUSH brush;
    int w, h;

    GetClientRect( hwnd, &rc );
    w = rc.right; h = rc.bottom;
    mem = CreateCompatibleDC( hdc );
    bmp = CreateCompatibleBitmap( hdc, max( w, 1 ), max( h, 1 ) );
    old_bmp = SelectObject( mem, bmp );

    brush = CreateSolidBrush( shell_color( SHC_BAR ) );
    FillRect( mem, &rc, brush );
    DeleteObject( brush );

    /* hairline on the edge that faces the desktop */
    SetRect( &r, 0, shell_cfg.position ? h - 1 : 0, w, shell_cfg.position ? h : 1 );
    brush = CreateSolidBrush( shell_color( SHC_BAR_BORDER ) );
    FillRect( mem, &r, brush );
    DeleteObject( brush );

    /* clock: time on the first line, date on the second */
    clock_rect( &r );
    {
        RECT t = r, d = r;
        int half = h / 2;
        t.top = max( 0, half - clock_time_px() - 1 ); t.bottom = half + 2;
        d.top = half + 1; d.bottom = min( h, half + clock_date_px() + 6 );
        t.right -= 10; d.right -= 10;
        shell_draw_text( mem, &t, clock_time, shell_color( SHC_BAR_TEXT ), shell_font( clock_time_px(), TRUE ),
                         DT_RIGHT | DT_BOTTOM | DT_SINGLELINE );
        shell_draw_text( mem, &d, clock_date, shell_color( SHC_BAR_SUBTEXT ), shell_font( clock_date_px(), FALSE ),
                         DT_RIGHT | DT_TOP | DT_SINGLELINE );
    }

    /* show desktop button */
    if (showdesk_w)
    {
        showdesk_rect( &r );
        if (showdesk_hover)
        {
            brush = CreateSolidBrush( shell_color( SHC_BAR_HOVER ) );
            FillRect( mem, &r, brush );
            DeleteObject( brush );
        }
        SetRect( &r, bar_w - showdesk_w, 4, bar_w - showdesk_w + 1, h - 4 );
        brush = CreateSolidBrush( shell_color( SHC_BAR_SUBTEXT ) );
        FillRect( mem, &r, brush );
        DeleteObject( brush );
    }

    BitBlt( hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY );
    SelectObject( mem, old_bmp );
    DeleteObject( bmp );
    DeleteDC( mem );
    EndPaint( hwnd, &ps );
}

static void show_bar_menu( HWND hwnd, int x, int y )
{
    HMENU menu = CreatePopupMenu();
    UINT cmd;

    if (!menu) return;
    AppendMenuW( menu, MF_STRING, 1, desktop_shown ? L"Restore windows" : L"Show the desktop" );
    AppendMenuW( menu, MF_STRING, 2, L"Task Manager" );
    AppendMenuW( menu, MF_SEPARATOR, 0, NULL );
    AppendMenuW( menu, MF_STRING | (shell_cfg.autohide ? MF_CHECKED : 0), 3, L"Auto-hide the taskbar" );
    AppendMenuW( menu, MF_STRING, 4, L"Taskbar settings" );

    taskbar_menu_begin();
    SetForegroundWindow( hwnd );
    cmd = TrackPopupMenu( menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | (shell_cfg.position ? TPM_TOPALIGN : TPM_BOTTOMALIGN),
                          x, y, 0, hwnd, NULL );
    taskbar_menu_end();
    DestroyMenu( menu );

    switch (cmd)
    {
    case 1: toggle_show_desktop(); break;
    case 2: ShellExecuteW( NULL, L"open", L"taskmgr.exe", NULL, NULL, SW_SHOWNORMAL ); break;
    case 3:
        shell_cfg.autohide = !shell_cfg.autohide;
        shell_config_save();
        tray_settings_changed();
        break;
    case 4: shell_settings_window_open( hwnd ); break;
    }
}

LRESULT taskbar_modern_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        paint_bar( hwnd );
        return 0;

    case WM_TIMER:
        if (wp == TIMER_CLOCK)
        {
            if (update_clock())
            {
                RECT r;
                clock_rect( &r );
                InvalidateRect( hwnd, &r, FALSE );
            }
        }
        else if (wp == TIMER_AUTOHIDE) autohide_tick();
        else if (wp == TIMER_BOOT)
        {
            KillTimer( hwnd, TIMER_BOOT );
            shell_ui_boot_ok();
        }
        return 0;

    case WM_MOUSEMOVE:
        {
            RECT r;
            POINT pt;
            BOOL over;

            pt.x = LP_X(lp); pt.y = LP_Y(lp);
            showdesk_rect( &r );
            over = showdesk_w && PtInRect( &r, pt );
            if (over != showdesk_hover)
            {
                TRACKMOUSEEVENT tme;
                showdesk_hover = over;
                tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = hwnd; tme.dwHoverTime = 0;
                TrackMouseEvent( &tme );
                InvalidateRect( hwnd, &r, FALSE );
            }
            return 0;
        }

    case WM_MOUSELEAVE:
        if (showdesk_hover)
        {
            RECT r;
            showdesk_hover = FALSE;
            showdesk_rect( &r );
            InvalidateRect( hwnd, &r, FALSE );
        }
        return 0;

    case WM_LBUTTONUP:
        {
            RECT r;
            POINT pt;
            pt.x = LP_X(lp); pt.y = LP_Y(lp);
            showdesk_rect( &r );
            if (showdesk_w && PtInRect( &r, pt )) toggle_show_desktop();
            return 0;
        }

    case WM_RBUTTONUP:
        {
            POINT pt;
            pt.x = LP_X(lp); pt.y = LP_Y(lp);
            ClientToScreen( hwnd, &pt );
            show_bar_menu( hwnd, pt.x, pt.y );
            return 0;
        }
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

void taskbar_modern_show(void)
{
    int sh = GetSystemMetrics( SM_CYSCREEN ), y;

    compute_metrics();
    y = shell_cfg.position ? 0 : sh - bar_h;
    if (!shell_cfg.autohide) bar_hidden = FALSE;
    if (shell_cfg.autohide && bar_hidden)
    {
        update_work_area();
        update_reveal();
        return;
    }
    if (shell_cfg.autohide)
        SetWindowPos( tray, HWND_TOPMOST, 0, y, bar_w, bar_h, SWP_NOACTIVATE | SWP_SHOWWINDOW );
    else
        SetWindowPos( tray, HWND_NOTOPMOST, 0, y, bar_w, bar_h, SWP_NOACTIVATE | SWP_SHOWWINDOW );
    update_work_area();
    update_reveal();
    taskbar_modern_sync();
    InvalidateRect( tray, NULL, TRUE );
}

/* settings changed: re-read, restart timers and lay everything out again */
void taskbar_modern_apply(void)
{
    shell_apply_window_style();
    update_clock();
    SetTimer( tray, TIMER_CLOCK, shell_cfg.clock_seconds ? 500 : 5000, NULL );
    taskbar_modern_show();
    startpanel_refresh();
    PostMessageW( GetDesktopWindow(), WM_SHELL_DESKTOP_REFRESH, 0, 0 );
}

BOOL taskbar_modern_init( HWND tray_wnd, const struct taskbar_ops *taskbar_ops )
{
    WNDCLASSW cls;

    tray = tray_wnd;
    ops = taskbar_ops;

    memset( &cls, 0, sizeof(cls) );
    cls.lpfnWndProc   = taskbtn_proc;
    cls.hCursor       = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
    cls.lpszClassName = taskbtn_class;
    if (!RegisterClassW( &cls ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;

    memset( &cls, 0, sizeof(cls) );
    cls.lpfnWndProc   = reveal_proc;
    cls.hCursor       = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
    cls.lpszClassName = reveal_class;
    if (!RegisterClassW( &cls ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;

    reveal_wnd = CreateWindowExW( WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, reveal_class, NULL, WS_POPUP,
                                  0, 0, 1, 1, NULL, NULL, NULL, NULL );

    compute_metrics();
    update_clock();
    SetTimer( tray, TIMER_CLOCK, shell_cfg.clock_seconds ? 500 : 5000, NULL );
    SetTimer( tray, TIMER_AUTOHIDE, AUTOHIDE_TICK, NULL );
    SetTimer( tray, TIMER_BOOT, BOOT_OK_MS, NULL );
    return TRUE;
}
