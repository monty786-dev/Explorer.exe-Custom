/*
 * Modern (Windows 10 style) shell UI for Winlator's explorer.exe
 * Shared code: settings, safe-mode guard, colors, fonts and drawing helpers.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include <stdlib.h>
#include <windows.h>

#include "wine/debug.h"
#include "shellui.h"

WINE_DEFAULT_DEBUG_CHANNEL(explorer);

struct shell_config shell_cfg;
static BOOL modern_ui;
static int  cached_dpi;
static HFONT font_cache[2][48];

#define ACCENT_COUNT 8
static const COLORREF accent_colors[ACCENT_COUNT] =
{
    RGB(0, 120, 215), RGB(0, 153, 188), RGB(16, 137, 62), RGB(255, 140, 0),
    RGB(232, 17, 35), RGB(194, 57, 179), RGB(136, 23, 152), RGB(122, 117, 116)
};
static const WCHAR *const accent_names[ACCENT_COUNT] =
{
    L"Blue", L"Cyan", L"Green", L"Orange", L"Red", L"Magenta", L"Purple", L"Gray"
};

/* ---------------------------------------------------------------- settings */

void shell_config_defaults( struct shell_config *cfg )
{
    cfg->enabled         = 1;
    cfg->height          = 40;
    cfg->position        = 0;
    cfg->autohide        = 0;
    cfg->reveal_bar      = 1;
    cfg->reveal_px       = 3;
    cfg->reveal_delay    = 150;
    cfg->hide_delay      = 600;
    cfg->show_titles     = 1;
    cfg->show_desktop_btn = 1;
    cfg->clock_24h       = 1;
    cfg->clock_seconds   = 0;
    cfg->dark            = 1;
    cfg->accent          = 0;
    cfg->win10_frames    = 1;
    cfg->desktop_icons   = 1;
}

static DWORD get_dword( HKEY key, const WCHAR *name, DWORD def )
{
    DWORD value, size = sizeof(value), type;
    if (RegQueryValueExW( key, name, NULL, &type, (BYTE *)&value, &size ) == ERROR_SUCCESS && type == REG_DWORD)
        return value;
    return def;
}

static void set_dword( HKEY key, const WCHAR *name, DWORD value )
{
    RegSetValueExW( key, name, 0, REG_DWORD, (const BYTE *)&value, sizeof(value) );
}

static DWORD clamp_dword( DWORD v, DWORD lo, DWORD hi )
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void shell_config_load(void)
{
    HKEY key;
    struct shell_config c;

    shell_config_defaults( &c );
    if (!RegOpenKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, KEY_READ, &key ))
    {
        c.enabled         = get_dword( key, L"Enabled", c.enabled );
        c.height          = get_dword( key, L"TaskbarHeight", c.height );
        c.position        = get_dword( key, L"TaskbarPosition", c.position );
        c.autohide        = get_dword( key, L"AutoHide", c.autohide );
        c.reveal_bar      = get_dword( key, L"RevealBar", c.reveal_bar );
        c.reveal_px       = get_dword( key, L"RevealThickness", c.reveal_px );
        c.reveal_delay    = get_dword( key, L"RevealDelay", c.reveal_delay );
        c.hide_delay      = get_dword( key, L"HideDelay", c.hide_delay );
        c.show_titles     = get_dword( key, L"ShowTitles", c.show_titles );
        c.show_desktop_btn = get_dword( key, L"ShowDesktopButton", c.show_desktop_btn );
        c.clock_24h       = get_dword( key, L"Clock24h", c.clock_24h );
        c.clock_seconds   = get_dword( key, L"ClockSeconds", c.clock_seconds );
        c.dark            = get_dword( key, L"Dark", c.dark );
        c.accent          = get_dword( key, L"Accent", c.accent );
        c.win10_frames    = get_dword( key, L"Win10Frames", c.win10_frames );
        c.desktop_icons   = get_dword( key, L"DesktopIcons", c.desktop_icons );
        RegCloseKey( key );
    }
    c.height       = clamp_dword( c.height, 28, 96 );
    c.position     = c.position ? 1 : 0;
    c.reveal_px    = clamp_dword( c.reveal_px, 1, 16 );
    c.reveal_delay = clamp_dword( c.reveal_delay, 0, 3000 );
    c.hide_delay   = clamp_dword( c.hide_delay, 0, 5000 );
    c.accent       = clamp_dword( c.accent, 0, ACCENT_COUNT - 1 );
    c.autohide     = c.autohide ? 1 : 0;
    c.dark         = c.dark ? 1 : 0;
    shell_cfg = c;
}

void shell_config_save(void)
{
    HKEY key;
    DWORD disp;

    if (RegCreateKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, NULL, 0, KEY_WRITE, NULL, &key, &disp )) return;
    set_dword( key, L"Enabled", shell_cfg.enabled );
    set_dword( key, L"TaskbarHeight", shell_cfg.height );
    set_dword( key, L"TaskbarPosition", shell_cfg.position );
    set_dword( key, L"AutoHide", shell_cfg.autohide );
    set_dword( key, L"RevealBar", shell_cfg.reveal_bar );
    set_dword( key, L"RevealThickness", shell_cfg.reveal_px );
    set_dword( key, L"RevealDelay", shell_cfg.reveal_delay );
    set_dword( key, L"HideDelay", shell_cfg.hide_delay );
    set_dword( key, L"ShowTitles", shell_cfg.show_titles );
    set_dword( key, L"ShowDesktopButton", shell_cfg.show_desktop_btn );
    set_dword( key, L"Clock24h", shell_cfg.clock_24h );
    set_dword( key, L"ClockSeconds", shell_cfg.clock_seconds );
    set_dword( key, L"Dark", shell_cfg.dark );
    set_dword( key, L"Accent", shell_cfg.accent );
    set_dword( key, L"Win10Frames", shell_cfg.win10_frames );
    set_dword( key, L"DesktopIcons", shell_cfg.desktop_icons );
    RegCloseKey( key );
}

/* ------------------------------------------------------------- safe mode */

static void write_safemode_note(void)
{
    static const char text[] =
        "The modern explorer UI did not finish starting last time, so it was switched off\r\n"
        "automatically and Wine's classic taskbar is used instead.\r\n"
        "To turn it on again run:  install_explorer.bat enable\r\n"
        "(or set HKCU\\Software\\Wine\\Explorer\\Shell  Enabled = 1)\r\n";
    WCHAR path[MAX_PATH];
    HANDLE file;
    DWORD written;

    if (!GetWindowsDirectoryW( path, MAX_PATH - 40 )) return;
    lstrcatW( path, L"\\explorer_modern_ui_disabled.txt" );
    file = CreateFileW( path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    if (file == INVALID_HANDLE_VALUE) return;
    WriteFile( file, text, sizeof(text) - 1, &written, NULL );
    CloseHandle( file );
}

BOOL shell_ui_wanted(void)
{
    shell_config_load();
    if (GetEnvironmentVariableW( L"WINE_EXPLORER_CLASSIC", NULL, 0 )) return FALSE;
    return shell_cfg.enabled != 0;
}

/* Boot guard: BootPending is set while the modern UI starts and cleared a few seconds after it
 * is up. If it is still set at the next start, the previous start crashed or never finished, so
 * the modern UI is switched off (once) and the classic Wine taskbar is used. */
BOOL shell_ui_init(void)
{
    HKEY key;
    DWORD disp;

    modern_ui = FALSE;
    if (!shell_ui_wanted()) return FALSE;
    if (RegCreateKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &key, &disp ))
        return FALSE;
    if (get_dword( key, L"BootPending", 0 ))
    {
        set_dword( key, L"Enabled", 0 );
        set_dword( key, L"BootPending", 0 );
        RegCloseKey( key );
        shell_cfg.enabled = 0;
        write_safemode_note();
        WARN( "previous start of the modern UI did not finish, falling back to the classic UI\n" );
        return FALSE;
    }
    set_dword( key, L"BootPending", 1 );
    RegCloseKey( key );
    modern_ui = TRUE;
    return TRUE;
}

BOOL shell_ui_modern(void)
{
    return modern_ui;
}

void shell_ui_boot_ok(void)
{
    HKEY key;

    if (RegOpenKeyExW( HKEY_CURRENT_USER, SHELL_REG_KEY, 0, KEY_WRITE, &key )) return;
    set_dword( key, L"BootPending", 0 );
    RegCloseKey( key );
}

/* ----------------------------------------------------------------- colors */

int shell_accent_count(void)
{
    return ACCENT_COUNT;
}

const WCHAR *shell_accent_name( int index )
{
    if (index < 0 || index >= ACCENT_COUNT) index = 0;
    return accent_names[index];
}

COLORREF shell_mix( COLORREF a, COLORREF b, int pb )
{
    int pa = 100 - pb;
    return RGB( (GetRValue(a) * pa + GetRValue(b) * pb) / 100,
                (GetGValue(a) * pa + GetGValue(b) * pb) / 100,
                (GetBValue(a) * pa + GetBValue(b) * pb) / 100 );
}

COLORREF shell_color( enum shell_color id )
{
    COLORREF accent = accent_colors[shell_cfg.accent < ACCENT_COUNT ? shell_cfg.accent : 0];

    if (id == SHC_ACCENT) return accent;
    if (id == SHC_ACCENT_DARK) return shell_mix( accent, RGB(0, 0, 0), 40 );
    if (id == SHC_DESKTOP) return shell_cfg.dark ? shell_mix( accent, RGB(0, 0, 0), 62 ) : shell_mix( accent, RGB(255, 255, 255), 25 );

    if (shell_cfg.dark)
    {
        switch (id)
        {
        case SHC_BAR:           return RGB(26, 26, 29);
        case SHC_BAR_HOVER:     return RGB(58, 58, 63);
        case SHC_BAR_ACTIVE:    return RGB(78, 78, 85);
        case SHC_BAR_TEXT:      return RGB(255, 255, 255);
        case SHC_BAR_SUBTEXT:   return RGB(185, 185, 190);
        case SHC_BAR_BORDER:    return RGB(52, 52, 56);
        case SHC_PANEL:         return RGB(31, 31, 34);
        case SHC_PANEL_RAIL:    return RGB(22, 22, 24);
        case SHC_PANEL_HOVER:   return RGB(58, 58, 63);
        case SHC_PANEL_TEXT:    return RGB(255, 255, 255);
        case SHC_PANEL_SUBTEXT: return RGB(170, 170, 176);
        case SHC_PANEL_BORDER:  return RGB(62, 62, 68);
        case SHC_EDIT:          return RGB(48, 48, 53);
        default: break;
        }
    }
    else
    {
        switch (id)
        {
        case SHC_BAR:           return RGB(236, 237, 241);
        case SHC_BAR_HOVER:     return RGB(212, 214, 222);
        case SHC_BAR_ACTIVE:    return RGB(190, 193, 205);
        case SHC_BAR_TEXT:      return RGB(20, 20, 24);
        case SHC_BAR_SUBTEXT:   return RGB(90, 90, 100);
        case SHC_BAR_BORDER:    return RGB(200, 202, 210);
        case SHC_PANEL:         return RGB(243, 243, 246);
        case SHC_PANEL_RAIL:    return RGB(228, 229, 234);
        case SHC_PANEL_HOVER:   return RGB(218, 220, 228);
        case SHC_PANEL_TEXT:    return RGB(20, 20, 24);
        case SHC_PANEL_SUBTEXT: return RGB(100, 100, 110);
        case SHC_PANEL_BORDER:  return RGB(205, 207, 215);
        case SHC_EDIT:          return RGB(255, 255, 255);
        default: break;
        }
    }
    return RGB(128, 128, 128);
}

/* ------------------------------------------------------------ dpi, fonts */

int shell_dpi(void)
{
    if (!cached_dpi)
    {
        HDC hdc = GetDC( NULL );
        cached_dpi = hdc ? GetDeviceCaps( hdc, LOGPIXELSY ) : 96;
        if (hdc) ReleaseDC( NULL, hdc );
        if (cached_dpi < 72) cached_dpi = 96;
    }
    return cached_dpi;
}

int shell_scale( int px )
{
    return MulDiv( px, shell_dpi(), 96 );
}

HFONT shell_font( int px, BOOL bold )
{
    int b = bold ? 1 : 0;

    if (px < 8) px = 8;
    if (px > 47) px = 47;
    if (!font_cache[b][px])
        font_cache[b][px] = CreateFontW( -px, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI" );
    return font_cache[b][px];
}

/* -------------------------------------------------------------- drawing */

void shell_round_rect( HDC hdc, const RECT *rc, int radius, COLORREF fill, COLORREF border )
{
    HBRUSH brush = CreateSolidBrush( fill ), old_brush;
    BOOL no_border = border == CLR_INVALID;
    HPEN pen = no_border ? GetStockObject( NULL_PEN ) : CreatePen( PS_SOLID, 1, border ), old_pen;
    int extra = no_border ? 1 : 0;

    old_brush = SelectObject( hdc, brush );
    old_pen = SelectObject( hdc, pen );
    if (radius > 0)
        RoundRect( hdc, rc->left, rc->top, rc->right + extra, rc->bottom + extra, radius * 2, radius * 2 );
    else
        Rectangle( hdc, rc->left, rc->top, rc->right + extra, rc->bottom + extra );
    SelectObject( hdc, old_brush );
    SelectObject( hdc, old_pen );
    DeleteObject( brush );
    if (!no_border) DeleteObject( pen );
}

void shell_draw_text( HDC hdc, const RECT *rc, const WCHAR *text, COLORREF color, HFONT font, UINT flags )
{
    RECT r = *rc;
    HFONT old = SelectObject( hdc, font );

    SetBkMode( hdc, TRANSPARENT );
    SetTextColor( hdc, color );
    DrawTextW( hdc, text, -1, &r, flags | DT_NOPREFIX );
    SelectObject( hdc, old );
}

static COLORREF tile_color( const WCHAR *name )
{
    static const COLORREF palette[] =
    {
        RGB(0, 120, 215), RGB(16, 137, 62), RGB(194, 57, 179), RGB(232, 17, 35), RGB(255, 140, 0),
        RGB(0, 153, 188), RGB(136, 23, 152), RGB(0, 99, 177), RGB(122, 117, 116), RGB(180, 80, 0)
    };
    unsigned int h = 5381;

    while (name && *name) h = h * 33 + (unsigned int)*name++;
    return palette[h % ARRAY_SIZE(palette)];
}

void shell_draw_letter_tile( HDC hdc, const RECT *rc, const WCHAR *name, int radius )
{
    WCHAR letter[2];
    const WCHAR *p = name;
    int size = min( rc->right - rc->left, rc->bottom - rc->top );
    int font_px = size * 55 / 100;

    while (p && *p && !IsCharAlphaNumericW( *p )) p++;
    letter[0] = (p && *p) ? (WCHAR)(ULONG_PTR)CharUpperW( (WCHAR *)(ULONG_PTR)*p ) : '?';
    letter[1] = 0;

    shell_round_rect( hdc, rc, radius, tile_color( name ), CLR_INVALID );
    shell_draw_text( hdc, rc, letter, RGB(255, 255, 255), shell_font( font_px, TRUE ),
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE );
}

void shell_draw_app_icon( HDC hdc, const RECT *rc, HICON icon, const WCHAR *name )
{
    int w = rc->right - rc->left, h = rc->bottom - rc->top;
    int size = min( w, h );

    if (icon)
        DrawIconEx( hdc, rc->left + (w - size) / 2, rc->top + (h - size) / 2, icon, size, size, 0, NULL, DI_NORMAL );
    else
        shell_draw_letter_tile( hdc, rc, name, max( 3, size / 6 ) );
}

void shell_draw_launcher( HDC hdc, const RECT *icon_rc, const RECT *title_rc, HICON icon, const WCHAR *title, int state )
{
    RECT bg, shadow, text = *title_rc;
    COLORREF desk = shell_color( SHC_DESKTOP );

    if (state)
    {
        bg.left   = min( icon_rc->left, title_rc->left ) - 3;
        bg.right  = max( icon_rc->right, title_rc->right ) + 3;
        bg.top    = icon_rc->top - 4;
        bg.bottom = title_rc->bottom + 3;
        if (state == 2)
            shell_round_rect( hdc, &bg, 2, shell_mix( desk, shell_color( SHC_ACCENT ), 55 ), shell_color( SHC_ACCENT ) );
        else
            shell_round_rect( hdc, &bg, 2, shell_mix( desk, RGB(255, 255, 255), 18 ), CLR_INVALID );
    }
    shell_draw_app_icon( hdc, icon_rc, icon, title );

    shadow = text;
    OffsetRect( &shadow, 1, 1 );
    shell_draw_text( hdc, &shadow, title, RGB(0, 0, 0), shell_font( 12, FALSE ),
                     DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL );
    shell_draw_text( hdc, &text, title, RGB(255, 255, 255), shell_font( 12, FALSE ),
                     DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL );
}

HICON shell_window_icon( HWND hwnd )
{
    DWORD_PTR result = 0;
    HICON icon = NULL;
    static const WPARAM kinds[] = { ICON_SMALL2, ICON_SMALL, ICON_BIG };
    unsigned int i;

    for (i = 0; i < ARRAY_SIZE(kinds) && !icon; i++)
        if (SendMessageTimeoutW( hwnd, WM_GETICON, kinds[i], 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &result ) && result)
            icon = (HICON)result;
    if (!icon) icon = (HICON)GetClassLongPtrW( hwnd, GCLP_HICONSM );
    if (!icon) icon = (HICON)GetClassLongPtrW( hwnd, GCLP_HICON );
    return icon;
}

/* Flat Windows 10 style window frames. Wine draws the window frames itself from the system
 * colors, so this gives flat captions and a colored border; real Windows 10 caption buttons
 * would need a visual style and are not part of explorer. Applied for this session only. */
void shell_apply_window_style(void)
{
    INT index[] = { COLOR_ACTIVECAPTION, COLOR_INACTIVECAPTION, COLOR_CAPTIONTEXT, COLOR_INACTIVECAPTIONTEXT,
                    COLOR_GRADIENTACTIVECAPTION, COLOR_GRADIENTINACTIVECAPTION, COLOR_ACTIVEBORDER,
                    COLOR_INACTIVEBORDER, COLOR_BACKGROUND };
    COLORREF color[ARRAY_SIZE(index)];
    COLORREF accent = shell_color( SHC_ACCENT );

    if (!shell_cfg.win10_frames) return;
    if (shell_cfg.dark)
    {
        color[0] = RGB(28, 28, 31);  color[1] = RGB(45, 45, 49);
        color[2] = RGB(255, 255, 255); color[3] = RGB(150, 150, 156);
        color[6] = accent;           color[7] = RGB(70, 70, 75);
    }
    else
    {
        color[0] = RGB(255, 255, 255); color[1] = RGB(243, 243, 243);
        color[2] = RGB(0, 0, 0);       color[3] = RGB(130, 130, 130);
        color[6] = accent;             color[7] = RGB(200, 200, 205);
    }
    color[4] = color[0];
    color[5] = color[1];
    color[8] = shell_color( SHC_DESKTOP );
    SetSysColors( ARRAY_SIZE(index), index, color );
    SystemParametersInfoW( SPI_SETGRADIENTCAPTIONS, 0, (void *)FALSE, 0 );
}
