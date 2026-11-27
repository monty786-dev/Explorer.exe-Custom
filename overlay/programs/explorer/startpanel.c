/*
 * Modern (Windows 10 style) Start panel for Winlator's explorer.exe
 *
 *   rail      : File Explorer, Settings, Power (the "power bar")
 *   middle    : search box and the alphabetical list of all apps (Start Menu .lnk files)
 *   right     : pinned tiles
 * Apps without an icon get a colored round-square tile with their first letter.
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
#include <shlobj.h>

#include "wine/debug.h"
#include "shellui.h"

WINE_DEFAULT_DEBUG_CHANNEL(explorer);

#define RAIL_W      48
#define LIST_W      288
#define TILES_W     316
#define ROW_H       40
#define HEADER_H    30
#define TILE_SIZE   92
#define TILE_GAP    4
#define PANEL_H     620

#define IDT_ICONS   1
#define IDC_SEARCH  100

#define S(x) shell_scale( x )
#define LP_X(lp) ((int)(short)LOWORD(lp))
#define LP_Y(lp) ((int)(short)HIWORD(lp))

static const WCHAR panel_class[] = L"WineStartPanel";

struct app { WCHAR *name; WCHAR *path; HICON icon; BOOL tried; };
struct pin { WCHAR *name; WCHAR *cmd; WCHAR *args; HICON icon; BOOL tried; };
struct row { int type; int idx; WCHAR letter; int y; int h; };   /* type: 0 header, 1 app, 2 pin result */

static struct app *apps;
static int app_count, app_cap;
static struct pin *pins;
static int pin_count, pin_cap;
static struct row *rows;
static int row_count, row_cap, content_h;
static DWORD last_scan;
static BOOL pins_loaded;

static HWND panel, edit;
static WNDPROC edit_orig;
static HBRUSH edit_brush;
static BOOL visible, menu_open;
static int scroll_y;
static WCHAR query[64];
static int hover_kind, hover_idx;
static BOOL pressing, press_moved, tracking;
static POINT press_pt;
static int press_scroll;

enum { HIT_NONE, HIT_RAIL, HIT_SEARCH, HIT_ROW, HIT_TILE };

struct layout
{
    int w, h, rail_w, list_x, list_w, tiles_x, tiles_w, tiles_on;
    int search_x, search_y, search_w, search_h, list_top, list_bottom, btn;
};

/* ---------------------------------------------------------------- strings */

static WCHAR lower_char( WCHAR c ) { return (WCHAR)(ULONG_PTR)CharLowerW( (WCHAR *)(ULONG_PTR)c ); }

static BOOL contains_ci( const WCHAR *hay, const WCHAR *needle )
{
    int hl = lstrlenW( hay ), nl = lstrlenW( needle ), i, j;

    for (i = 0; i + nl <= hl; i++)
    {
        for (j = 0; j < nl; j++)
            if (lower_char( hay[i + j] ) != lower_char( needle[j] )) break;
        if (j == nl) return TRUE;
    }
    return FALSE;
}

static BOOL ends_with_ci( const WCHAR *s, const WCHAR *suffix )
{
    int sl = lstrlenW( s ), xl = lstrlenW( suffix );
    return sl >= xl && !lstrcmpiW( s + sl - xl, suffix );
}

static WCHAR *dup_str( const WCHAR *s )
{
    WCHAR *p;
    if (!s) return NULL;
    if (!(p = malloc( (lstrlenW( s ) + 1) * sizeof(WCHAR) ))) return NULL;
    lstrcpyW( p, s );
    return p;
}

static WCHAR letter_of( const WCHAR *name )
{
    WCHAR c = name && name[0] ? name[0] : '#';
    if (!IsCharAlphaW( c )) return '#';
    return (WCHAR)(ULONG_PTR)CharUpperW( (WCHAR *)(ULONG_PTR)c );
}

/* -------------------------------------------------------------------- apps */

static void free_apps(void)
{
    int i;
    for (i = 0; i < app_count; i++)
    {
        free( apps[i].name ); free( apps[i].path );
        if (apps[i].icon) DestroyIcon( apps[i].icon );
    }
    free( apps );
    apps = NULL; app_count = app_cap = 0;
}

static void add_app( const WCHAR *name, const WCHAR *path )
{
    int i;
    struct app *a;

    if (contains_ci( name, L"uninstall" )) return;
    for (i = 0; i < app_count; i++) if (!lstrcmpiW( apps[i].name, name )) return;
    if (app_count == app_cap)
    {
        int cap = app_cap ? app_cap * 2 : 64;
        struct app *n = realloc( apps, cap * sizeof(*apps) );
        if (!n) return;
        apps = n; app_cap = cap;
    }
    a = &apps[app_count];
    a->name = dup_str( name );
    a->path = dup_str( path );
    a->icon = NULL;
    a->tried = FALSE;
    if (!a->name || !a->path) { free( a->name ); free( a->path ); return; }
    app_count++;
}

static void scan_dir( const WCHAR *dir, int depth )
{
    WIN32_FIND_DATAW fd;
    WCHAR pattern[MAX_PATH], path[MAX_PATH], name[MAX_PATH];
    HANDLE h;

    if (lstrlenW( dir ) > MAX_PATH - 8) return;
    lstrcpyW( pattern, dir );
    lstrcatW( pattern, L"\\*" );
    if ((h = FindFirstFileW( pattern, &fd )) == INVALID_HANDLE_VALUE) return;
    do
    {
        if (fd.cFileName[0] == '.') continue;
        if (lstrlenW( dir ) + lstrlenW( fd.cFileName ) + 2 >= MAX_PATH) continue;
        lstrcpyW( path, dir );
        lstrcatW( path, L"\\" );
        lstrcatW( path, fd.cFileName );
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (depth < 3) scan_dir( path, depth + 1 );
        }
        else if (ends_with_ci( fd.cFileName, L".lnk" ))
        {
            lstrcpyW( name, fd.cFileName );
            name[lstrlenW( name ) - 4] = 0;
            add_app( name, path );
        }
    } while (FindNextFileW( h, &fd ));
    FindClose( h );
}

static int compare_apps( const void *a, const void *b )
{
    return lstrcmpiW( ((const struct app *)a)->name, ((const struct app *)b)->name );
}

static void scan_apps(void)
{
    WCHAR dir[MAX_PATH];

    free_apps();
    if (SHGetSpecialFolderPathW( NULL, dir, CSIDL_PROGRAMS, FALSE )) scan_dir( dir, 0 );
    if (SHGetSpecialFolderPathW( NULL, dir, CSIDL_COMMON_PROGRAMS, FALSE )) scan_dir( dir, 0 );
    if (app_count > 1) qsort( apps, app_count, sizeof(*apps), compare_apps );
    last_scan = GetTickCount();
}

/* -------------------------------------------------------------------- pins */

static void free_pins(void)
{
    int i;
    for (i = 0; i < pin_count; i++)
    {
        free( pins[i].name ); free( pins[i].cmd ); free( pins[i].args );
        if (pins[i].icon) DestroyIcon( pins[i].icon );
    }
    free( pins );
    pins = NULL; pin_count = pin_cap = 0;
}

static void add_pin( const WCHAR *name, const WCHAR *cmd, const WCHAR *args )
{
    struct pin *p;

    if (pin_count == pin_cap)
    {
        int cap = pin_cap ? pin_cap * 2 : 16;
        struct pin *n = realloc( pins, cap * sizeof(*pins) );
        if (!n) return;
        pins = n; pin_cap = cap;
    }
    p = &pins[pin_count];
    p->name = dup_str( name );
    p->cmd  = dup_str( cmd );
    p->args = (args && args[0]) ? dup_str( args ) : NULL;
    p->icon = NULL;
    p->tried = FALSE;
    if (!p->name || !p->cmd) { free( p->name ); free( p->cmd ); free( p->args ); return; }
    pin_count++;
}

static void default_pins(void)
{
    add_pin( L"File Explorer",   L"explorer.exe",   L"C:\\" );
    add_pin( L"Settings",        L"shell:settings", NULL );
    add_pin( L"Notepad",         L"notepad.exe",    NULL );
    add_pin( L"Control Panel",   L"control.exe",    NULL );
    add_pin( L"Task Manager",    L"taskmgr.exe",    NULL );
    add_pin( L"Registry Editor", L"regedit.exe",    NULL );
    add_pin( L"Wine Config",     L"winecfg.exe",    NULL );
    add_pin( L"Command Prompt",  L"cmd.exe",        NULL );
    add_pin( L"Uninstaller",     L"uninstaller.exe", NULL );
}

/* registry value "Pinned" (REG_MULTI_SZ): one "name<TAB>command<TAB>arguments" string per tile */
static void load_pins(void)
{
    HKEY key;
    DWORD size = 0, type;
    WCHAR *data = NULL, *p;
    BOOL found = FALSE;

    free_pins();
    if (!RegOpenKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, KEY_READ, &key ))
    {
        if (!RegQueryValueExW( key, L"Pinned", NULL, &type, NULL, &size ) && type == REG_MULTI_SZ && size >= 4 &&
            (data = malloc( size + 4 * sizeof(WCHAR) )))
        {
            if (!RegQueryValueExW( key, L"Pinned", NULL, &type, (BYTE *)data, &size ))
            {
                data[size / sizeof(WCHAR)] = 0;
                data[size / sizeof(WCHAR) + 1] = 0;
                found = TRUE;
                for (p = data; *p; p += lstrlenW( p ) + 1)
                {
                    WCHAR *name = p, *cmd = NULL, *args = NULL, *q;
                    for (q = p; *q; q++)
                    {
                        if (*q != '\t') continue;
                        *q = 0;
                        if (!cmd) cmd = q + 1; else if (!args) args = q + 1;
                    }
                    if (cmd && cmd[0]) add_pin( name, cmd, args );
                }
            }
            free( data );
        }
        RegCloseKey( key );
    }
    if (!found) default_pins();
    pins_loaded = TRUE;
}

static void save_pins(void)
{
    HKEY key;
    DWORD disp;
    size_t total = 2, len;
    WCHAR *buf, *p;
    int i;

    for (i = 0; i < pin_count; i++)
        total += lstrlenW( pins[i].name ) + lstrlenW( pins[i].cmd ) + (pins[i].args ? lstrlenW( pins[i].args ) : 0) + 3;
    if (!(buf = malloc( total * sizeof(WCHAR) ))) return;
    p = buf;
    for (i = 0; i < pin_count; i++)
    {
        lstrcpyW( p, pins[i].name ); p += lstrlenW( p ); *p++ = '\t';
        lstrcpyW( p, pins[i].cmd );  p += lstrlenW( p ); *p++ = '\t';
        if (pins[i].args) { lstrcpyW( p, pins[i].args ); p += lstrlenW( p ); }
        *p++ = 0;
    }
    *p++ = 0;
    len = (p - buf) * sizeof(WCHAR);
    if (!RegCreateKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, NULL, 0, KEY_WRITE, NULL, &key, &disp ))
    {
        RegSetValueExW( key, L"Pinned", 0, REG_MULTI_SZ, (const BYTE *)buf, (DWORD)len );
        RegCloseKey( key );
    }
    free( buf );
}

static int find_pin( const WCHAR *cmd )
{
    int i;
    for (i = 0; i < pin_count; i++) if (!lstrcmpiW( pins[i].cmd, cmd )) return i;
    return -1;
}

/* ------------------------------------------------------------------- icons */

static HICON load_icon_for( const WCHAR *cmd )
{
    HICON icon = NULL;
    WCHAR full[MAX_PATH];

    if (!cmd || !cmd[0] || !lstrcmpiW( cmd, L"shell:settings" )) return NULL;
    if (ends_with_ci( cmd, L".lnk" )) icon = shell_load_link_icon( cmd, TRUE );
    if (!icon)
    {
        if (SearchPathW( NULL, cmd, L".exe", MAX_PATH, full, NULL ) || (lstrlenW( cmd ) < MAX_PATH && lstrcpyW( full, cmd )))
            if (ExtractIconExW( full, 0, &icon, NULL, 1 ) < 1) icon = NULL;
    }
    return icon;
}

/* load a couple of icons per tick, tiles first, then the rows that are on screen */
static BOOL load_icons_tick(void)
{
    int budget = 3, i, view_top, view_bottom;
    BOOL loaded = FALSE;
    RECT rc;

    GetClientRect( panel, &rc );
    for (i = 0; i < pin_count && budget; i++)
        if (!pins[i].tried) { pins[i].tried = TRUE; pins[i].icon = load_icon_for( pins[i].cmd ); budget--; loaded = TRUE; }
    view_top = scroll_y - S( ROW_H );
    view_bottom = scroll_y + rc.bottom;
    for (i = 0; i < row_count && budget; i++)
    {
        struct row *r = &rows[i];
        struct app *a;
        struct pin *p;
        if (r->type == 0 || r->y + r->h < view_top || r->y > view_bottom) continue;
        if (r->type == 1)
        {
            a = &apps[r->idx];
            if (!a->tried) { a->tried = TRUE; a->icon = load_icon_for( a->path ); budget--; loaded = TRUE; }
        }
        else
        {
            p = &pins[r->idx];
            if (!p->tried) { p->tried = TRUE; p->icon = load_icon_for( p->cmd ); budget--; loaded = TRUE; }
        }
    }
    return loaded;
}

/* -------------------------------------------------------------------- rows */

static void add_row( int type, int idx, WCHAR letter, int y, int h )
{
    struct row *r;
    if (row_count == row_cap)
    {
        int cap = row_cap ? row_cap * 2 : 128;
        struct row *n = realloc( rows, cap * sizeof(*rows) );
        if (!n) return;
        rows = n; row_cap = cap;
    }
    r = &rows[row_count++];
    r->type = type; r->idx = idx; r->letter = letter; r->y = y; r->h = h;
}

static void build_rows(void)
{
    int i, y = 0, rh = S( ROW_H ), hh = S( HEADER_H );
    WCHAR last = 0;

    row_count = 0;
    if (!query[0])
    {
        for (i = 0; i < app_count; i++)
        {
            WCHAR l = letter_of( apps[i].name );
            if (l != last) { add_row( 0, i, l, y, hh ); y += hh; last = l; }
            add_row( 1, i, 0, y, rh );
            y += rh;
        }
    }
    else
    {
        for (i = 0; i < pin_count; i++)
            if (contains_ci( pins[i].name, query )) { add_row( 2, i, 0, y, rh ); y += rh; }
        for (i = 0; i < app_count; i++)
            if (contains_ci( apps[i].name, query )) { add_row( 1, i, 0, y, rh ); y += rh; }
    }
    content_h = y;
}

/* ------------------------------------------------------------------ layout */

static void get_layout( struct layout *L )
{
    RECT rc;

    GetClientRect( panel, &rc );
    L->w = rc.right;
    L->h = rc.bottom;
    L->rail_w = S( RAIL_W );
    L->tiles_on = L->w >= S( RAIL_W + LIST_W + 220 );
    L->tiles_w = L->tiles_on ? L->w - L->rail_w - S( LIST_W ) : 0;
    L->list_x = L->rail_w;
    L->list_w = L->w - L->rail_w - L->tiles_w;
    L->tiles_x = L->list_x + L->list_w;
    L->search_x = L->list_x + S( 12 );
    L->search_y = S( 14 );
    L->search_w = L->list_w - S( 24 );
    L->search_h = S( 38 );
    L->list_top = L->search_y + L->search_h + S( 10 );
    L->list_bottom = L->h - S( 8 );
    L->btn = S( 48 );
}

static void rail_rect( const struct layout *L, int i, RECT *rc )       /* 0 files, 1 settings, 2 power */
{
    SetRect( rc, 0, L->h - L->btn * (3 - i), L->rail_w, L->h - L->btn * (2 - i) );
}

static void tile_rect( const struct layout *L, int i, RECT *rc )
{
    int col = i % 3, row = i / 3, ts = S( TILE_SIZE ), gap = S( TILE_GAP );
    int x = L->tiles_x + S( 12 ) + col * (ts + gap), y = S( 52 ) + row * (ts + gap);
    SetRect( rc, x, y, x + ts, y + ts );
}

static int max_scroll( const struct layout *L )
{
    int view = L->list_bottom - L->list_top;
    return content_h > view ? content_h - view : 0;
}

static void clamp_scroll( const struct layout *L )
{
    int m = max_scroll( L );
    if (scroll_y > m) scroll_y = m;
    if (scroll_y < 0) scroll_y = 0;
}

static int hit_test( int x, int y, int *idx )
{
    struct layout L;
    RECT rc;
    int i;

    *idx = -1;
    if (!panel) return HIT_NONE;
    get_layout( &L );
    for (i = 0; i < 3; i++)
    {
        rail_rect( &L, i, &rc );
        if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) { *idx = i; return HIT_RAIL; }
    }
    if (x >= L.search_x && x < L.search_x + L.search_w && y >= L.search_y && y < L.search_y + L.search_h) return HIT_SEARCH;
    if (x >= L.list_x && x < L.list_x + L.list_w && y >= L.list_top && y < L.list_bottom)
    {
        int cy = y - L.list_top + scroll_y;
        for (i = 0; i < row_count; i++)
            if (rows[i].type != 0 && cy >= rows[i].y && cy < rows[i].y + rows[i].h) { *idx = i; return HIT_ROW; }
        return HIT_NONE;
    }
    if (L.tiles_on)
        for (i = 0; i < pin_count; i++)
        {
            tile_rect( &L, i, &rc );
            if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) { *idx = i; return HIT_TILE; }
        }
    return HIT_NONE;
}

/* ---------------------------------------------------------------- painting */

static void draw_rail_glyph( HDC hdc, int kind, const RECT *btn, COLORREF color )
{
    int cx = (btn->left + btn->right) / 2, cy = (btn->top + btn->bottom) / 2, r = S( 8 );
    HPEN pen = CreatePen( PS_SOLID, max( 2, S( 2 ) ), color ), old_pen = SelectObject( hdc, pen );
    HBRUSH old_brush = SelectObject( hdc, GetStockObject( NULL_BRUSH ) );
    HBRUSH brush;
    RECT rc;

    if (kind == 0)       /* folder */
    {
        SetRect( &rc, cx - r - 1, cy - r + S( 2 ), cx + r + 1, cy + r );
        Rectangle( hdc, rc.left, rc.top, rc.right, rc.bottom );
        MoveToEx( hdc, rc.left, rc.top, NULL ); LineTo( hdc, rc.left, rc.top - S( 3 ) );
        LineTo( hdc, cx - 1, rc.top - S( 3 ) ); LineTo( hdc, cx + 2, rc.top );
    }
    else if (kind == 1)  /* gear */
    {
        int d = r * 7 / 10, i;
        Ellipse( hdc, cx - r * 2 / 3, cy - r * 2 / 3, cx + r * 2 / 3, cy + r * 2 / 3 );
        brush = CreateSolidBrush( color );
        for (i = 0; i < 8; i++)
        {
            static const int dx[8] = { 0, 7, 10, 7, 0, -7, -10, -7 }, dy[8] = { -10, -7, 0, 7, 10, 7, 0, -7 };
            int px = cx + dx[i] * r / 10, py = cy + dy[i] * r / 10, t = max( 1, S( 1 ) + 1 );
            SetRect( &rc, px - t, py - t, px + t + 1, py + t + 1 );
            FillRect( hdc, &rc, brush );
        }
        DeleteObject( brush );
        (void)d;
    }
    else                 /* power */
    {
        Ellipse( hdc, cx - r, cy - r + 1, cx + r, cy + r + 1 );
        brush = CreateSolidBrush( shell_color( SHC_PANEL_RAIL ) );
        SetRect( &rc, cx - S( 3 ), cy - r - 1, cx + S( 3 ), cy - r / 2 );
        FillRect( hdc, &rc, brush );
        DeleteObject( brush );
        MoveToEx( hdc, cx, cy - r - 1, NULL );
        LineTo( hdc, cx, cy - 1 );
    }
    SelectObject( hdc, old_brush );
    SelectObject( hdc, old_pen );
    DeleteObject( pen );
}

static void draw_search_box( HDC hdc, const struct layout *L )
{
    RECT rc;
    HPEN pen, old_pen;
    HBRUSH old_brush;
    int cx = L->search_x + S( 18 ), cy = L->search_y + L->search_h / 2 - 1, r = S( 5 );

    SetRect( &rc, L->search_x, L->search_y, L->search_x + L->search_w, L->search_y + L->search_h );
    shell_round_rect( hdc, &rc, 2, shell_color( SHC_EDIT ), edit && GetFocus() == edit ? shell_color( SHC_ACCENT ) : shell_color( SHC_PANEL_BORDER ) );
    pen = CreatePen( PS_SOLID, max( 1, S( 2 ) ), shell_color( SHC_PANEL_SUBTEXT ) );
    old_pen = SelectObject( hdc, pen );
    old_brush = SelectObject( hdc, GetStockObject( NULL_BRUSH ) );
    Ellipse( hdc, cx - r, cy - r, cx + r, cy + r );
    MoveToEx( hdc, cx + r * 7 / 10, cy + r * 7 / 10, NULL );
    LineTo( hdc, cx + r + S( 4 ), cy + r + S( 4 ) );
    SelectObject( hdc, old_brush );
    SelectObject( hdc, old_pen );
    DeleteObject( pen );
}

static void draw_list( HDC hdc, const struct layout *L )
{
    int i, rh = S( ROW_H ), view = L->list_bottom - L->list_top;
    RECT rc, icon_rc, text_rc;
    COLORREF text = shell_color( SHC_PANEL_TEXT );

    IntersectClipRect( hdc, L->list_x, L->list_top, L->list_x + L->list_w, L->list_bottom );
    for (i = 0; i < row_count; i++)
    {
        struct row *r = &rows[i];
        int y = L->list_top + r->y - scroll_y;
        const WCHAR *name;
        HICON icon;

        if (y + r->h < L->list_top || y > L->list_bottom) continue;
        if (r->type == 0)
        {
            WCHAR l[2];
            l[0] = r->letter; l[1] = 0;
            SetRect( &rc, L->list_x + S( 12 ), y, L->list_x + S( 12 ) + S( 28 ), y + r->h );
            shell_draw_text( hdc, &rc, l, shell_color( SHC_ACCENT ), shell_font( S( 15 ), TRUE ), DT_LEFT | DT_VCENTER | DT_SINGLELINE );
            continue;
        }
        name = r->type == 1 ? apps[r->idx].name : pins[r->idx].name;
        icon = r->type == 1 ? apps[r->idx].icon : pins[r->idx].icon;
        SetRect( &rc, L->list_x + S( 4 ), y, L->list_x + L->list_w - S( 10 ), y + rh - 1 );
        if (hover_kind == HIT_ROW && hover_idx == i) shell_round_rect( hdc, &rc, 0, shell_color( SHC_PANEL_HOVER ), CLR_INVALID );
        SetRect( &icon_rc, L->list_x + S( 12 ), y + (rh - S( 26 )) / 2, L->list_x + S( 12 ) + S( 26 ), y + (rh - S( 26 )) / 2 + S( 26 ) );
        shell_draw_app_icon( hdc, &icon_rc, icon, name );
        SetRect( &text_rc, icon_rc.right + S( 12 ), y, L->list_x + L->list_w - S( 16 ), y + rh - 1 );
        shell_draw_text( hdc, &text_rc, name, text, shell_font( S( 14 ), FALSE ), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS );
    }
    SelectClipRgn( hdc, NULL );

    if (content_h > view)
    {
        int th = max( S( 28 ), view * view / content_h );
        int ty = L->list_top + (int)((long long)(view - th) * scroll_y / max( 1, content_h - view ));
        SetRect( &rc, L->list_x + L->list_w - S( 6 ), ty, L->list_x + L->list_w - S( 3 ), ty + th );
        shell_round_rect( hdc, &rc, 1, shell_color( SHC_PANEL_BORDER ), CLR_INVALID );
    }
    if (!row_count)
    {
        SetRect( &rc, L->list_x + S( 12 ), L->list_top, L->list_x + L->list_w - S( 12 ), L->list_top + S( 40 ) );
        shell_draw_text( hdc, &rc, query[0] ? L"No results" : L"No apps found in the Start Menu folders",
                         shell_color( SHC_PANEL_SUBTEXT ), shell_font( S( 13 ), FALSE ), DT_LEFT | DT_VCENTER | DT_SINGLELINE );
    }
}

static void draw_tiles( HDC hdc, const struct layout *L )
{
    int i;
    RECT rc, icon_rc, label_rc;

    if (!L->tiles_on) return;
    SetRect( &rc, L->tiles_x + S( 12 ), S( 16 ), L->tiles_x + L->tiles_w - S( 12 ), S( 44 ) );
    shell_draw_text( hdc, &rc, L"Pinned", shell_color( SHC_PANEL_TEXT ), shell_font( S( 15 ), TRUE ), DT_LEFT | DT_VCENTER | DT_SINGLELINE );
    for (i = 0; i < pin_count; i++)
    {
        COLORREF bg = shell_color( SHC_ACCENT );
        int is = S( 36 );
        tile_rect( L, i, &rc );
        if (hover_kind == HIT_TILE && hover_idx == i) bg = shell_mix( bg, RGB(255, 255, 255), 16 );
        shell_round_rect( hdc, &rc, 0, bg, CLR_INVALID );
        SetRect( &icon_rc, (rc.left + rc.right - is) / 2, rc.top + S( 14 ), (rc.left + rc.right + is) / 2, rc.top + S( 14 ) + is );
        shell_draw_app_icon( hdc, &icon_rc, pins[i].icon, pins[i].name );
        SetRect( &label_rc, rc.left + S( 8 ), rc.bottom - S( 28 ), rc.right - S( 6 ), rc.bottom - S( 4 ) );
        shell_draw_text( hdc, &label_rc, pins[i].name, RGB(255, 255, 255), shell_font( S( 12 ), FALSE ),
                         DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS );
    }
}

static void paint_panel( HWND hwnd )
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint( hwnd, &ps ), mem;
    HBITMAP bmp, old_bmp;
    struct layout L;
    RECT rc;
    int i;

    get_layout( &L );
    mem = CreateCompatibleDC( hdc );
    bmp = CreateCompatibleBitmap( hdc, max( L.w, 1 ), max( L.h, 1 ) );
    old_bmp = SelectObject( mem, bmp );

    SetRect( &rc, 0, 0, L.w, L.h );
    shell_round_rect( mem, &rc, 0, shell_color( SHC_PANEL ), shell_color( SHC_PANEL_BORDER ) );
    SetRect( &rc, 1, 1, L.rail_w, L.h - 1 );
    shell_round_rect( mem, &rc, 0, shell_color( SHC_PANEL_RAIL ), CLR_INVALID );

    for (i = 0; i < 3; i++)
    {
        rail_rect( &L, i, &rc );
        if (hover_kind == HIT_RAIL && hover_idx == i) shell_round_rect( mem, &rc, 0, shell_color( SHC_PANEL_HOVER ), CLR_INVALID );
        draw_rail_glyph( mem, i, &rc, shell_color( SHC_PANEL_TEXT ) );
    }
    draw_search_box( mem, &L );
    draw_list( mem, &L );
    draw_tiles( mem, &L );

    BitBlt( hdc, 0, 0, L.w, L.h, mem, 0, 0, SRCCOPY );
    SelectObject( mem, old_bmp );
    DeleteObject( bmp );
    DeleteDC( mem );
    EndPaint( hwnd, &ps );
}

/* ----------------------------------------------------------------- actions */

static void layout_edit(void)
{
    struct layout L;
    if (!panel || !edit) return;
    get_layout( &L );
    MoveWindow( edit, L.search_x + S( 40 ), L.search_y + S( 8 ), L.search_w - S( 52 ), L.search_h - S( 16 ), TRUE );
    SendMessageW( edit, WM_SETFONT, (WPARAM)shell_font( S( 15 ), FALSE ), TRUE );
}

static void launch( const WCHAR *cmd, const WCHAR *args )
{
    startpanel_hide();
    if (!lstrcmpiW( cmd, L"shell:settings" )) { shell_settings_window_open( NULL ); return; }
    ShellExecuteW( NULL, L"open", cmd, args, NULL, SW_SHOWNORMAL );
}

static void launch_row( int ri )
{
    struct row *r;
    if (ri < 0 || ri >= row_count) return;
    r = &rows[ri];
    if (r->type == 1) launch( apps[r->idx].path, NULL );
    else if (r->type == 2) launch( pins[r->idx].cmd, pins[r->idx].args );
}

static void power_menu( int x, int y )
{
    HMENU menu = CreatePopupMenu();
    UINT cmd;

    if (!menu) return;
    AppendMenuW( menu, MF_STRING, 1, L"Run..." );
    AppendMenuW( menu, MF_STRING, 2, L"Task Manager" );
    AppendMenuW( menu, MF_SEPARATOR, 0, NULL );
    AppendMenuW( menu, MF_STRING, 3, L"Exit desktop" );
    menu_open = TRUE;
    taskbar_menu_begin();
    cmd = TrackPopupMenu( menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, x, y, 0, panel, NULL );
    taskbar_menu_end();
    menu_open = FALSE;
    DestroyMenu( menu );
    switch (cmd)
    {
    case 1: startpanel_hide(); run_dialog(); break;
    case 2: startpanel_hide(); ShellExecuteW( NULL, L"open", L"taskmgr.exe", NULL, NULL, SW_SHOWNORMAL ); break;
    case 3: startpanel_hide(); shut_down( NULL ); break;
    }
}

static void item_menu( int kind, int idx, int x, int y )
{
    HMENU menu = CreatePopupMenu();
    UINT cmd;
    const WCHAR *path = NULL, *name = NULL;
    int pin_index = -1;

    if (!menu) return;
    if (kind == HIT_ROW)
    {
        struct row *r = &rows[idx];
        if (r->type == 1) { path = apps[r->idx].path; name = apps[r->idx].name; pin_index = find_pin( path ); }
        else { pin_index = r->idx; name = pins[r->idx].name; }
    }
    else pin_index = idx;

    AppendMenuW( menu, MF_STRING, 1, L"Open" );
    AppendMenuW( menu, MF_STRING, 2, pin_index >= 0 ? L"Unpin from Start" : L"Pin to Start" );
    menu_open = TRUE;
    taskbar_menu_begin();
    cmd = TrackPopupMenu( menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, panel, NULL );
    taskbar_menu_end();
    menu_open = FALSE;
    DestroyMenu( menu );

    if (cmd == 1)
    {
        if (kind == HIT_ROW) launch_row( idx );
        else if (idx >= 0 && idx < pin_count) launch( pins[idx].cmd, pins[idx].args );
    }
    else if (cmd == 2)
    {
        if (pin_index >= 0)
        {
            free( pins[pin_index].name ); free( pins[pin_index].cmd ); free( pins[pin_index].args );
            if (pins[pin_index].icon) DestroyIcon( pins[pin_index].icon );
            memmove( &pins[pin_index], &pins[pin_index + 1], (pin_count - pin_index - 1) * sizeof(*pins) );
            pin_count--;
        }
        else if (path && name && pin_count < 24)
        {
            add_pin( name, path, NULL );
        }
        save_pins();
        build_rows();
        InvalidateRect( panel, NULL, FALSE );
    }
}

static void scroll_by( int delta )
{
    struct layout L;
    get_layout( &L );
    scroll_y += delta;
    clamp_scroll( &L );
    InvalidateRect( panel, NULL, FALSE );
    SetTimer( panel, IDT_ICONS, 40, NULL );
}

static void query_changed(void)
{
    WCHAR text[ARRAY_SIZE(query)];

    GetWindowTextW( edit, text, ARRAY_SIZE(text) );
    if (!lstrcmpW( text, query )) return;
    lstrcpyW( query, text );
    scroll_y = 0;
    build_rows();
    InvalidateRect( panel, NULL, FALSE );
    SetTimer( panel, IDT_ICONS, 40, NULL );
}

static LRESULT CALLBACK edit_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { startpanel_hide(); return 0; }
        if (wp == VK_RETURN) { build_rows(); if (row_count) { int i; for (i = 0; i < row_count; i++) if (rows[i].type) { launch_row( i ); break; } } return 0; }
        if (wp == VK_DOWN) { scroll_by( S( ROW_H ) * 2 ); return 0; }
        if (wp == VK_UP) { scroll_by( -S( ROW_H ) * 2 ); return 0; }
        break;
    case WM_CHAR:
        if (wp == VK_RETURN || wp == VK_ESCAPE) return 0;
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect( panel, NULL, FALSE );
        break;
    }
    return CallWindowProcW( edit_orig, hwnd, msg, wp, lp );
}

static void rebuild_brushes(void)
{
    if (edit_brush) DeleteObject( edit_brush );
    edit_brush = CreateSolidBrush( shell_color( SHC_EDIT ) );
}

static LRESULT CALLBACK panel_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        paint_panel( hwnd );
        return 0;

    case WM_CTLCOLOREDIT:
        SetTextColor( (HDC)wp, shell_color( SHC_PANEL_TEXT ) );
        SetBkColor( (HDC)wp, shell_color( SHC_EDIT ) );
        return (LRESULT)edit_brush;

    case WM_COMMAND:
        if (LOWORD( wp ) == IDC_SEARCH && HIWORD( wp ) == EN_CHANGE) query_changed();
        return 0;

    case WM_ACTIVATE:
        if (LOWORD( wp ) == WA_INACTIVE && visible && !menu_open) startpanel_hide();
        return 0;

    case WM_TIMER:
        if (wp == IDT_ICONS)
        {
            if (load_icons_tick()) InvalidateRect( hwnd, NULL, FALSE );
            else KillTimer( hwnd, IDT_ICONS );
        }
        return 0;

    case WM_MOUSEMOVE:
        {
            int idx, kind = hit_test( LP_X(lp), LP_Y(lp), &idx );
            if (!tracking)
            {
                TRACKMOUSEEVENT tme;
                tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = hwnd; tme.dwHoverTime = 0;
                TrackMouseEvent( &tme );
                tracking = TRUE;
            }
            if (kind != hover_kind || idx != hover_idx)
            {
                hover_kind = kind; hover_idx = idx;
                InvalidateRect( hwnd, NULL, FALSE );
            }
            if (pressing && (wp & MK_LBUTTON))
            {
                if (!press_moved && abs( LP_Y(lp) - press_pt.y ) > S( 6 )) press_moved = TRUE;
                if (press_moved)
                {
                    struct layout L;
                    get_layout( &L );
                    scroll_y = press_scroll - (LP_Y(lp) - press_pt.y);
                    clamp_scroll( &L );
                    InvalidateRect( hwnd, NULL, FALSE );
                    SetTimer( hwnd, IDT_ICONS, 40, NULL );
                }
            }
            return 0;
        }

    case WM_MOUSELEAVE:
        tracking = FALSE;
        if (hover_kind != HIT_NONE) { hover_kind = HIT_NONE; hover_idx = -1; InvalidateRect( hwnd, NULL, FALSE ); }
        return 0;

    case WM_LBUTTONDOWN:
        {
            int idx, kind = hit_test( LP_X(lp), LP_Y(lp), &idx );
            pressing = TRUE;
            press_moved = FALSE;
            press_pt.x = LP_X(lp); press_pt.y = LP_Y(lp);
            press_scroll = scroll_y;
            if (kind == HIT_ROW || kind == HIT_NONE) SetCapture( hwnd );
            return 0;
        }

    case WM_LBUTTONUP:
        {
            BOOL moved = press_moved;
            int idx, kind;
            if (GetCapture() == hwnd) ReleaseCapture();
            if (!pressing) return 0;
            pressing = FALSE;
            press_moved = FALSE;
            if (moved) return 0;
            kind = hit_test( LP_X(lp), LP_Y(lp), &idx );
            if (kind == HIT_ROW) launch_row( idx );
            else if (kind == HIT_TILE) launch( pins[idx].cmd, pins[idx].args );
            else if (kind == HIT_SEARCH) SetFocus( edit );
            else if (kind == HIT_RAIL)
            {
                if (idx == 0) { startpanel_hide(); ShellExecuteW( NULL, L"open", L"explorer.exe", L"C:\\", NULL, SW_SHOWNORMAL ); }
                else if (idx == 1) { startpanel_hide(); shell_settings_window_open( NULL ); }
                else
                {
                    struct layout L;
                    RECT rc;
                    POINT pt;
                    get_layout( &L );
                    rail_rect( &L, 2, &rc );
                    pt.x = rc.right; pt.y = rc.bottom;
                    ClientToScreen( hwnd, &pt );
                    power_menu( pt.x, pt.y );
                }
            }
            return 0;
        }

    case WM_RBUTTONUP:
        {
            int idx, kind = hit_test( LP_X(lp), LP_Y(lp), &idx );
            if (kind == HIT_ROW || kind == HIT_TILE)
            {
                POINT pt;
                pt.x = LP_X(lp); pt.y = LP_Y(lp);
                ClientToScreen( hwnd, &pt );
                item_menu( kind, idx, pt.x, pt.y );
            }
            return 0;
        }

    case WM_MOUSEWHEEL:
        scroll_by( -(int)(short)HIWORD( wp ) * S( ROW_H ) * 2 / WHEEL_DELTA );
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) startpanel_hide();
        return 0;

    case WM_DESTROY:
        panel = edit = NULL;
        visible = FALSE;
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static BOOL ensure_window(void)
{
    WNDCLASSW cls;

    if (panel) return TRUE;
    memset( &cls, 0, sizeof(cls) );
    cls.lpfnWndProc   = panel_proc;
    cls.hCursor       = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
    cls.lpszClassName = panel_class;
    if (!RegisterClassW( &cls ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return FALSE;

    panel = CreateWindowExW( WS_EX_TOOLWINDOW | WS_EX_TOPMOST, panel_class, L"Start", WS_POPUP,
                             0, 0, 100, 100, NULL, NULL, NULL, NULL );
    if (!panel) return FALSE;
    edit = CreateWindowExW( 0, L"EDIT", NULL, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10,
                            panel, (HMENU)(UINT_PTR)IDC_SEARCH, NULL, NULL );
    if (edit)
    {
        edit_orig = (WNDPROC)SetWindowLongPtrW( edit, GWLP_WNDPROC, (LONG_PTR)edit_proc );
        SendMessageW( edit, EM_SETLIMITTEXT, ARRAY_SIZE(query) - 1, 0 );
    }
    rebuild_brushes();
    return TRUE;
}

static void place_panel(void)
{
    RECT bar;
    int sw = GetSystemMetrics( SM_CXSCREEN ), sh = GetSystemMetrics( SM_CYSCREEN );
    int w = S( RAIL_W + LIST_W + TILES_W ), h = S( PANEL_H ), x = 0, y;

    if (!taskbar_get_rect( &bar )) SetRect( &bar, 0, sh - S( 40 ), sw, sh );
    if (w > sw) w = sw;
    if (h > sh - (bar.bottom - bar.top) - S( 4 )) h = sh - (bar.bottom - bar.top) - S( 4 );
    y = bar.top > 0 ? bar.top - h : bar.bottom;
    SetWindowPos( panel, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE );
    layout_edit();
}

/* ------------------------------------------------------------------ public */

BOOL startpanel_visible(void)
{
    return visible;
}

void startpanel_hide(void)
{
    if (!visible || !panel) return;
    visible = FALSE;
    KillTimer( panel, IDT_ICONS );
    ShowWindow( panel, SW_HIDE );
    taskbar_modern_sync();
}

void startpanel_toggle(void)
{
    if (visible) { startpanel_hide(); return; }
    if (!ensure_window()) return;
    if (!pins_loaded) load_pins();
    if (!app_count || GetTickCount() - last_scan > 15000) scan_apps();

    query[0] = 0;
    SetWindowTextW( edit, L"" );
    scroll_y = 0;
    hover_kind = HIT_NONE; hover_idx = -1;
    build_rows();
    place_panel();
    visible = TRUE;
    ShowWindow( panel, SW_SHOW );
    SetForegroundWindow( panel );
    SetFocus( edit );
    InvalidateRect( panel, NULL, FALSE );
    SetTimer( panel, IDT_ICONS, 40, NULL );
    taskbar_modern_sync();
}

/* colors/sizes changed in the settings */
void startpanel_refresh(void)
{
    if (!panel) return;
    rebuild_brushes();
    build_rows();
    if (visible) place_panel();
    InvalidateRect( panel, NULL, TRUE );
}
