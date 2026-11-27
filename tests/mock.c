/* Host-side mock of the Win32 pieces used by the modern shell UI: windows, messages, GDI recording, registry, file system. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "windows.h"
#include "shellapi.h"
#include "shlobj.h"
#include "commctrl.h"
#include "shellui.h"

/* ---------- recorded drawing ---------- */
typedef struct { char t; int a, b, c, d, e, f; unsigned c1, c2; int px, bold, flags, list; char text[120]; } Op;
Op *lists[3000]; int nops[3000], caps[3000], nlists = 1;
static void init_lists(void) __attribute__((constructor));
static int new_list(void) { int l = nlists++; caps[l] = 256; lists[l] = malloc(sizeof(Op) * caps[l]); nops[l] = 0; return l; }
static void init_lists(void) { if (!lists[0]) { caps[0] = 256; lists[0] = malloc(sizeof(Op) * 256); nops[0] = 0; } }
static Op *push(int l, char t) { if (nops[l] >= caps[l]) { caps[l] *= 2; lists[l] = realloc(lists[l], sizeof(Op) * caps[l]); } Op *o = &lists[l][nops[l]++]; memset(o, 0, sizeof *o); o->t = t; return o; }
typedef struct { int type; unsigned color; int px, bold, list; } Obj;      /* 1 brush 2 pen 3 font 4 bitmap */
static Obj objs[400000]; static int nobj = 1;
typedef struct { int target, brush, pen, font; unsigned tcolor; } DCs;
static DCs dcs[40000]; static int ndc = 1;
static int newobj(int t, unsigned c) { objs[nobj].type = t; objs[nobj].color = c; return nobj++; }
static DCs *D(HDC h) { return &dcs[(int)(size_t)h - 1]; }
static HDC newdc(int target) { dcs[ndc].target = target; dcs[ndc].brush = dcs[ndc].pen = dcs[ndc].font = 0; dcs[ndc].tcolor = 0; ndc++; return (HDC)(size_t)ndc; }
static void w2a(const WCHAR *w, char *o, int cap) { int n = 0; while (w && *w && n < cap - 4) { WCHAR c = *w++; if (c < 0x80) o[n++] = c; else if (c < 0x800) { o[n++] = 0xC0 | (c >> 6); o[n++] = 0x80 | (c & 63); } else { o[n++] = 0xE0 | (c >> 12); o[n++] = 0x80 | ((c >> 6) & 63); o[n++] = 0x80 | (c & 63); } } o[n] = 0; }
void a2w(const char *a, WCHAR *o) { while (*a) *o++ = (unsigned char)*a++; *o = 0; }
static int weq(const WCHAR *w, const char *a) { while (*w && *a) { if (*w != (unsigned char)*a) return 0; w++; a++; } return !*w && !*a; }

HBRUSH CreateSolidBrush(COLORREF c) { return (HBRUSH)(size_t)newobj(1, c); }
HPEN CreatePen(int s, int w, COLORREF c) { int o = newobj(2, c); objs[o].px = s; return (HPEN)(size_t)o; }
BOOL DeleteObject(void *o) { return 1; }
HGDIOBJ GetStockObject(int i) { int o = newobj(i == NULL_PEN ? 2 : 1, 0); if (i == NULL_PEN) objs[o].px = 5; if (i == NULL_BRUSH) objs[o].px = -1; return (HGDIOBJ)(size_t)o; }
HGDIOBJ SelectObject(HDC dc, void *ob) { DCs *d = D(dc); int o = (int)(size_t)ob, prev = 0; Obj *p = &objs[o];
    if (p->type == 1) { prev = d->brush; d->brush = o; } else if (p->type == 2) { prev = d->pen; d->pen = o; } else if (p->type == 3) { prev = d->font; d->font = o; } else if (p->type == 4) { d->target = p->list; }
    return (HGDIOBJ)(size_t)prev; }
HFONT CreateFontW(int h, int a, int b, int c, int wt, DWORD i, DWORD u, DWORD s, DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, LPCWSTR f) { int o = newobj(3, 0); objs[o].px = -h; objs[o].bold = wt >= 600; return (HFONT)(size_t)o; }
int SetBkMode(HDC d, int m) { return 1; } COLORREF SetTextColor(HDC d, COLORREF c) { D(d)->tcolor = c; return 0; } COLORREF SetBkColor(HDC d, COLORREF c) { return 0; }
int FillRect(HDC dc, const RECT *r, HBRUSH b) { Op *o = push(D(dc)->target, 'F'); o->a = r->left; o->b = r->top; o->c = r->right - r->left; o->d = r->bottom - r->top; o->c1 = objs[(int)(size_t)b].color; return 1; }
static void shp(HDC dc, char t, int l, int tp, int r, int b, int rw) { DCs *d = D(dc); Op *o = push(d->target, t); o->a = l; o->b = tp; o->c = r - l - 1; o->d = b - tp - 1; o->e = rw;
    int nb = objs[d->brush].px == -1; o->c1 = nb ? 0xFFFFFFFE : objs[d->brush].color; o->c2 = (objs[d->pen].px == 5) ? 0xFFFFFFFF : objs[d->pen].color; }
BOOL RoundRect(HDC dc, int l, int t, int r, int b, int w, int h) { shp(dc, 'R', l, t, r, b, w); return 1; }
BOOL Rectangle(HDC dc, int l, int t, int r, int b) { shp(dc, 'R', l, t, r, b, 0); return 1; }
BOOL Ellipse(HDC dc, int l, int t, int r, int b) { shp(dc, 'E', l, t, r, b, 0); return 1; }
BOOL MoveToEx(HDC dc, int x, int y, POINT *p) { D(dc)->tcolor = D(dc)->tcolor; return 1; }
BOOL LineTo(HDC dc, int x, int y) { return 1; }
int DrawTextW(HDC dc, LPCWSTR s, int n, RECT *r, UINT fl) { DCs *d = D(dc); Op *o = push(d->target, 'T'); o->a = r->left; o->b = r->top; o->c = r->right - r->left; o->d = r->bottom - r->top; o->flags = fl; o->c1 = d->tcolor; o->px = objs[d->font].px; o->bold = objs[d->font].bold; w2a(s, o->text, 120); return 1; }
BOOL GetTextExtentPoint32W(HDC dc, LPCWSTR s, int n, SIZE *z) { int px = objs[D(dc)->font].px; z->cx = n * px * 56 / 100; z->cy = px + 4; return 1; }
int IntersectClipRect(HDC d, int a, int b, int c, int e) { return 1; } int SelectClipRgn(HDC d, HRGN r) { return 1; }
HDC GetDC(HWND w) { return newdc(0); } int ReleaseDC(HWND w, HDC d) { return 1; } int GetDeviceCaps(HDC d, int i) { return 96; }
HDC CreateCompatibleDC(HDC dc) { return newdc(0); }
HBITMAP CreateCompatibleBitmap(HDC dc, int w, int h) { int o = newobj(4, 0); objs[o].list = new_list(); return (HBITMAP)(size_t)o; }
BOOL DeleteDC(HDC d) { return 1; }
BOOL BitBlt(HDC dst, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop) { Op *o = push(D(dst)->target, 'B'); o->a = x; o->b = y; o->c = w; o->d = h; o->list = D(src)->target; return 1; }
BOOL DrawIconEx(HDC dc, int x, int y, HICON ic, int w, int h, UINT f, HBRUSH b, UINT g) { Op *o = push(D(dc)->target, 'I'); o->a = x; o->b = y; o->c = w; o->d = h; o->e = (int)(size_t)ic; return 1; }
BOOL DestroyIcon(HICON i) { return 1; }
BOOL IsCharAlphaNumericW(WCHAR c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c > 127; }
BOOL IsCharAlphaW(WCHAR c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c > 127; }
LPWSTR CharUpperW(LPWSTR p) { size_t v = (size_t)p; if (v < 0x10000) { WCHAR c = v; if (c >= 'a' && c <= 'z') c -= 32; return (LPWSTR)(size_t)c; } for (; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; return p; }
LPWSTR CharLowerW(LPWSTR p) { size_t v = (size_t)p; if (v < 0x10000) { WCHAR c = v; if (c >= 'A' && c <= 'Z') c += 32; return (LPWSTR)(size_t)c; } return p; }
int lstrlenW(LPCWSTR s) { int n = 0; while (s[n]) n++; return n; }
LPWSTR lstrcpyW(LPWSTR d, LPCWSTR s) { WCHAR *r = d; while ((*d++ = *s++)) {} return r; }
LPWSTR lstrcatW(LPWSTR d, LPCWSTR s) { lstrcpyW(d + lstrlenW(d), s); return d; }
LPWSTR lstrcpynW(LPWSTR d, LPCWSTR s, int n) { int i = 0; for (; i < n - 1 && s[i]; i++) d[i] = s[i]; if (n > 0) d[i] = 0; return d; }
int lstrcmpW(LPCWSTR a, LPCWSTR b) { while (*a && *a == *b) { a++; b++; } return (int)*a - (int)*b; }
int lstrcmpiW(LPCWSTR a, LPCWSTR b) { while (*a && (*a | 32) == (*b | 32)) { a++; b++; } return (int)(*a | 32) - (int)(*b | 32); }
int MulDiv(int a, int b, int c) { return (int)(((long long)a * b + c / 2) / c); }
int wsprintfW(LPWSTR out, LPCWSTR fmt, ...) { char f[200], tmp[300]; w2a(fmt, f, 200); va_list ap; __builtin_va_start(ap, fmt); vsnprintf(tmp, 300, f, ap); __builtin_va_end(ap); a2w(tmp, out); return strlen(tmp); }
BOOL SetRect(RECT *r, int a, int b, int c, int d) { r->left = a; r->top = b; r->right = c; r->bottom = d; return 1; }
BOOL OffsetRect(RECT *r, int x, int y) { r->left += x; r->right += x; r->top += y; r->bottom += y; return 1; }
BOOL InflateRect(RECT *r, int x, int y) { r->left -= x; r->right += x; r->top -= y; r->bottom += y; return 1; }
BOOL PtInRect(const RECT *r, POINT p) { return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
BOOL UnionRect(RECT *d, const RECT *a, const RECT *b) { d->left = min(a->left, b->left); d->top = min(a->top, b->top); d->right = max(a->right, b->right); d->bottom = max(a->bottom, b->bottom); return 1; }
BOOL IntersectRect(RECT *d, const RECT *a, const RECT *b) { d->left = max(a->left, b->left); d->top = max(a->top, b->top); d->right = min(a->right, b->right); d->bottom = min(a->bottom, b->bottom); return d->left < d->right && d->top < d->bottom; }

/* ---------- time / misc ---------- */
DWORD GetLastError(void) { return 0; } DWORD GetTickCount(void) { static DWORD t = 100000; t += 90; return t; }
void GetLocalTime(SYSTEMTIME *st) { memset(st, 0, sizeof *st); st->wYear = 2026; st->wMonth = 11; st->wDay = 25; st->wDayOfWeek = 3; st->wHour = 21; st->wMinute = 47; st->wSecond = 9; }
int GetTimeFormatW(DWORD l, DWORD f, const SYSTEMTIME *st, LPCWSTR fmt, LPWSTR out, int n) { char t[40]; if (f & TIME_FORCE24HOURFORMAT) snprintf(t, 40, (f & TIME_NOSECONDS) ? "%02d:%02d" : "%02d:%02d:%02d", st->wHour, st->wMinute, st->wSecond); else snprintf(t, 40, (f & TIME_NOSECONDS) ? "%d:%02d PM" : "%d:%02d:%02d PM", st->wHour - 12, st->wMinute, st->wSecond); a2w(t, out); return strlen(t); }
int GetDateFormatW(DWORD l, DWORD f, const SYSTEMTIME *st, LPCWSTR fmt, LPWSTR out, int n) { char t[40]; snprintf(t, 40, "%d/%d/%d", st->wMonth, st->wDay, st->wYear); a2w(t, out); return strlen(t); }
DWORD GetEnvironmentVariableW(LPCWSTR n, LPWSTR b, DWORD s) { return 0; }
UINT GetWindowsDirectoryW(LPWSTR b, UINT n) { a2w("C:\\windows", b); return 10; }
HANDLE CreateFileW(LPCWSTR n, DWORD a, DWORD s, void *sa, DWORD d, DWORD f, HANDLE t) { return INVALID_HANDLE_VALUE; }
BOOL WriteFile(HANDLE h, LPCVOID b, DWORD n, DWORD *w, void *o) { return 1; } BOOL CloseHandle(HANDLE h) { return 1; }
DWORD SearchPathW(LPCWSTR p, LPCWSTR f, LPCWSTR e, DWORD n, LPWSTR b, LPWSTR *fp) { char t[300], x[200]; w2a(f, x, 200); snprintf(t, 300, "C:\\windows\\system32\\%s", x); a2w(t, b); return strlen(t); }
UINT ExtractIconExW(LPCWSTR path, int i, HICON *l, HICON *s, UINT n) { char p[300]; w2a(path, p, 300); if (strcasestr(p, "notepad") || strcasestr(p, "explorer") || strcasestr(p, "regedit") || strcasestr(p, "control")) { *l = (HICON)(size_t)(100 + (strlen(p) % 7)); return 1; } return 0; }
HINSTANCE ShellExecuteW(HWND h, LPCWSTR op, LPCWSTR f, LPCWSTR p, LPCWSTR d, int s) { char a[300], b[300] = ""; w2a(f, a, 300); if (p) w2a(p, b, 300); printf("   [exec] %s %s\n", a, b); return (HINSTANCE)33; }
BOOL SHGetSpecialFolderPathW(HWND h, LPWSTR p, int csidl, BOOL c) { a2w(csidl == CSIDL_PROGRAMS ? "C:\\users\\xuser\\Start Menu\\Programs" : "C:\\ProgramData\\Start Menu\\Programs", p); return 1; }
BOOL InitCommonControlsEx(const INITCOMMONCONTROLSEX *i) { return 1; }
BOOL SetSysColors(int n, const INT *i, const COLORREF *c) { printf("   [SetSysColors] %d colors, caption=%06x\n", n, c[0]); return 1; }
RECT last_workarea;
BOOL SystemParametersInfoW(UINT a, UINT b, void *p, UINT c) { if (a == SPI_SETWORKAREA) { last_workarea = *(RECT *)p; } return 1; }

/* ---------- registry ---------- */
static struct { char name[40]; DWORD type; unsigned char data[2048]; DWORD size; } regv[64]; static int nreg; static int key_exists;
static int rfind(const WCHAR *n) { char a[40]; w2a(n, a, 40); for (int i = 0; i < nreg; i++) if (!strcmp(regv[i].name, a)) return i; return -1; }
LONG RegOpenKeyExW(HKEY k, LPCWSTR s, DWORD o, DWORD m, HKEY *r) { if (!key_exists) return 2; *r = (HKEY)1; return 0; }
LONG RegCreateKeyExW(HKEY k, LPCWSTR s, DWORD o, LPWSTR c, DWORD op, DWORD m, void *sa, HKEY *r, DWORD *d) { key_exists = 1; *r = (HKEY)1; return 0; }
LONG RegCloseKey(HKEY k) { return 0; }
LONG RegQueryValueExW(HKEY k, LPCWSTR n, DWORD *res, DWORD *t, BYTE *d, DWORD *sz) { int i = rfind(n); if (i < 0) return 2; if (t) *t = regv[i].type; if (d) { if (*sz < regv[i].size) return 234; memcpy(d, regv[i].data, regv[i].size); } *sz = regv[i].size; return 0; }
LONG RegSetValueExW(HKEY k, LPCWSTR n, DWORD r, DWORD t, const BYTE *d, DWORD sz) { int i = rfind(n); if (i < 0) { i = nreg++; w2a(n, regv[i].name, 40); } regv[i].type = t; regv[i].size = sz; memcpy(regv[i].data, d, sz); return 0; }
DWORD reg_get_dword_test(const char *name) { for (int i = 0; i < nreg; i++) if (!strcmp(regv[i].name, name)) return *(DWORD *)regv[i].data; return 0xdead; }
void reg_set_dword_test(const char *name, DWORD v) { WCHAR w[40]; a2w(name, w); key_exists = 1; RegSetValueExW(0, w, 0, REG_DWORD, (BYTE *)&v, 4); }

/* ---------- fake Start Menu files ---------- */
typedef struct { const char *dir; const char *name; int isdir; } Ent;
static const Ent ents[] = {
  {"C:\\users\\xuser\\Start Menu\\Programs", "Accessories", 1},
  {"C:\\users\\xuser\\Start Menu\\Programs\\Accessories", "Calculator.lnk", 0}, {"C:\\users\\xuser\\Start Menu\\Programs\\Accessories", "Paint.lnk", 0}, {"C:\\users\\xuser\\Start Menu\\Programs\\Accessories", "WordPad.lnk", 0},
  {"C:\\ProgramData\\Start Menu\\Programs", "7-Zip File Manager.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Discord.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Epic Games Launcher.lnk", 0},
  {"C:\\ProgramData\\Start Menu\\Programs", "Mozilla Firefox.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Notepad++.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "OBS Studio.lnk", 0},
  {"C:\\ProgramData\\Start Menu\\Programs", "Steam.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Uninstall Steam.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "VLC media player.lnk", 0},
  {"C:\\ProgramData\\Start Menu\\Programs", "Visual Studio Code.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Winamp.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Zoom.lnk", 0},
  {"C:\\ProgramData\\Start Menu\\Programs", "_hidden tool.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Blender.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Chrome.lnk", 0}, {"C:\\ProgramData\\Start Menu\\Programs", "Git Bash.lnk", 0},
  {0, 0, 0} };
static Ent fl[64]; static int fln, fli;
static void fillfd(WIN32_FIND_DATAW *fd) { memset(fd, 0, sizeof *fd); a2w(fl[fli].name, fd->cFileName); fd->dwFileAttributes = fl[fli].isdir ? FILE_ATTRIBUTE_DIRECTORY : 0x20; fli++; }
HANDLE FindFirstFileW(LPCWSTR pat, WIN32_FIND_DATAW *fd) { char a[500]; w2a(pat, a, 500); char *s = strrchr(a, '\\'); *s = 0; fln = fli = 0; for (const Ent *e = ents; e->dir; e++) if (!strcasecmp(e->dir, a) && fln < 64) fl[fln++] = *e; if (!fln) return INVALID_HANDLE_VALUE; fillfd(fd); return (HANDLE)77; }
BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW *fd) { if (fli >= fln) return 0; fillfd(fd); return 1; } BOOL FindClose(HANDLE h) { return 1; }

/* ---------- windows ---------- */
typedef struct { int used; WNDPROC proc; WCHAR cls[40]; int builtin; HWND parent; DWORD style, ex; RECT r; int vis, dirty, surf; WCHAR text[160]; LONG_PTR ud; UINT_PTR id; int check, tpos, sel, rgn; int topmost; int lo, hi; } W;
W wins[200]; int nwins;
static struct { WCHAR name[40]; WNDPROC proc; } classes[20]; static int ncls;
#define HW(i) ((HWND)(size_t)((i) + 1))
#define WI(h) ((int)(size_t)(h) - 1)
static W *Wd(HWND h) { int i = WI(h); return (i >= 0 && i < nwins) ? &wins[i] : NULL; }
HWND last_menu_cmd_dummy;
LRESULT builtin_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    W *w = Wd(h); if (!w) return 0;
    switch (m) {
    case BM_SETCHECK: w->check = wp; return 0; case BM_GETCHECK: return w->check;
    case TBM_SETPOS: w->tpos = lp; return 0; case TBM_GETPOS: return w->tpos; case TBM_SETRANGE: w->lo = (short)LOWORD(lp); w->hi = (short)HIWORD(lp); return 0; case TCM_GETCURSEL: return w->sel;
    case CB_ADDSTRING: return 0; case CB_SETCURSEL: w->sel = wp; return 0; case CB_GETCURSEL: return w->sel;
    default: return 0; }
}
ATOM RegisterClassW(const WNDCLASSW *c) { for (int i = 0; i < ncls; i++) if (!lstrcmpW(classes[i].name, c->lpszClassName)) return 0; lstrcpynW(classes[ncls].name, c->lpszClassName, 40); classes[ncls++].proc = c->lpfnWndProc; return 1; }
HWND CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR text, DWORD st, int x, int y, int w, int h, HWND par, HMENU menu, HINSTANCE inst, LPVOID lp) {
    W *wd = &wins[nwins]; memset(wd, 0, sizeof *wd); wd->used = 1; HWND hw = HW(nwins); nwins++;
    lstrcpynW(wd->cls, cls, 40); wd->parent = par; wd->style = st; wd->ex = ex; SetRect(&wd->r, x, y, x + w, y + h); wd->vis = !!(st & WS_VISIBLE); wd->surf = new_list();
    wd->id = (UINT_PTR)menu; if (text) lstrcpynW(wd->text, text, 160);
    wd->proc = NULL; for (int i = 0; i < ncls; i++) if (!lstrcmpW(classes[i].name, cls)) wd->proc = classes[i].proc;
    if (!wd->proc) { wd->builtin = 1; wd->proc = builtin_proc; }
    else { CREATESTRUCTW cs; memset(&cs, 0, sizeof cs); cs.lpCreateParams = lp; wd->proc(hw, WM_NCCREATE, 0, (LPARAM)&cs); }
    if (wd->vis) wd->dirty = 1;
    return hw; }
LRESULT DefWindowProcW(HWND h, UINT m, WPARAM w, LPARAM l) { return 0; }
LRESULT CallWindowProcW(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l) { return p(h, m, w, l); }
BOOL DestroyWindow(HWND h) { W *w = Wd(h); if (!w) return 0; if (!w->builtin) w->proc(h, WM_DESTROY, 0, 0); w->vis = 0; w->used = 0; for (int i = 0; i < nwins; i++) if (wins[i].parent == h) { wins[i].vis = 0; wins[i].used = 0; } return 1; }
BOOL ShowWindow(HWND h, int c) { W *w = Wd(h); if (!w) return 0; w->vis = c != 0; if (c) w->dirty = 1; return 1; }
int showasync_log; BOOL ShowWindowAsync(HWND h, int c) { printf("   [ShowWindowAsync] %p cmd=%d\n", h, c); showasync_log++; return 1; }
BOOL IsWindow(HWND h) { return 1; }
BOOL SetWindowPos(HWND h, HWND after, int x, int y, int w, int hh, UINT fl) { W *wd = Wd(h); if (!wd) return 1;
    if (!(fl & SWP_NOMOVE)) { wd->r.right = x + (wd->r.right - wd->r.left); wd->r.bottom = y + (wd->r.bottom - wd->r.top); wd->r.left = x; wd->r.top = y; }
    if (!(fl & SWP_NOSIZE)) { wd->r.right = wd->r.left + w; wd->r.bottom = wd->r.top + hh; }
    if (fl & SWP_SHOWWINDOW) { if (!wd->vis) wd->dirty = 1; wd->vis = 1; } if (fl & SWP_HIDEWINDOW) wd->vis = 0;
    if (after == HWND_TOPMOST) wd->topmost = 1; if (after == HWND_NOTOPMOST) wd->topmost = 0;
    if (wd->vis && !(fl & SWP_NOSIZE)) wd->dirty = 1; return 1; }
BOOL MoveWindow(HWND h, int x, int y, int w, int hh, BOOL r) { return SetWindowPos(h, NULL, x, y, w, hh, 0); }
BOOL IsWindowVisible(HWND h) { W *w = Wd(h); if (!w) return 1; if (!w->vis) return 0; if (w->parent && !IsWindowVisible(w->parent)) return 0; return 1; }
BOOL IsIconic(HWND h) { return 0; }
BOOL GetClientRect(HWND h, RECT *r) { W *w = Wd(h); if (!w) { SetRect(r, 0, 0, 1280, 720); return 1; } SetRect(r, 0, 0, w->r.right - w->r.left, w->r.bottom - w->r.top); return 1; }
static void screen_origin(HWND h, int *x, int *y) { *x = *y = 0; for (W *w = Wd(h); w; w = Wd(w->parent)) { *x += w->r.left; *y += w->r.top; } }
BOOL GetWindowRect(HWND h, RECT *r) { W *w = Wd(h); int x, y; screen_origin(h, &x, &y); SetRect(r, x, y, x + (w->r.right - w->r.left), y + (w->r.bottom - w->r.top)); return 1; }
BOOL ClientToScreen(HWND h, POINT *p) { int x, y; screen_origin(h, &x, &y); p->x += x; p->y += y; return 1; }
BOOL ScreenToClient(HWND h, POINT *p) { int x, y; screen_origin(h, &x, &y); p->x -= x; p->y -= y; return 1; }
int MapWindowPoints(HWND from, HWND to, POINT *pts, UINT n) { int fx = 0, fy = 0, tx = 0, ty = 0; if (from) screen_origin(from, &fx, &fy); if (to) screen_origin(to, &tx, &ty); for (UINT i = 0; i < n; i++) { pts[i].x += fx - tx; pts[i].y += fy - ty; } return 0; }
BOOL InvalidateRect(HWND h, const RECT *r, BOOL e) { W *w = Wd(h); if (w && w->vis) w->dirty = 1; return 1; } BOOL ValidateRect(HWND h, const RECT *r) { return 1; }
HDC BeginPaint(HWND h, PAINTSTRUCT *ps) { W *w = Wd(h); nops[w->surf] = 0; ps->hdc = newdc(w->surf); return ps->hdc; } BOOL EndPaint(HWND h, const PAINTSTRUCT *ps) { return 1; }
struct { HWND h; UINT_PTR id; UINT ms; } timers[32]; int ntimers;
UINT_PTR SetTimer(HWND h, UINT_PTR id, UINT ms, void *p) { for (int i = 0; i < ntimers; i++) if (timers[i].h == h && timers[i].id == id) { timers[i].ms = ms; return id; } timers[ntimers].h = h; timers[ntimers].id = id; timers[ntimers++].ms = ms; return id; }
BOOL KillTimer(HWND h, UINT_PTR id) { for (int i = 0; i < ntimers; i++) if (timers[i].h == h && timers[i].id == id) { timers[i] = timers[--ntimers]; return 1; } return 0; }
HWND capture; HWND SetCapture(HWND h) { HWND o = capture; capture = h; return o; } BOOL ReleaseCapture(void) { capture = NULL; return 1; } HWND GetCapture(void) { return capture; }
HWND focus; HWND SetFocus(HWND h) { focus = h; return NULL; } HWND GetFocus(void) { return focus; }
HWND fgwin = (HWND)0x9002; BOOL SetForegroundWindow(HWND h) { fgwin = h; return 1; } HWND GetForegroundWindow(void) { return fgwin; } HWND GetAncestor(HWND h, UINT f) { return h; }
HWND GetWindow(HWND h, UINT c) { return NULL; } HWND GetDesktopWindow(void) { return (HWND)0x5000; }
LONG GetWindowLongW(HWND h, int i) { W *w = Wd(h); if (!w) return i == GWL_STYLE ? (WS_MINIMIZEBOX | WS_VISIBLE) : 0; return i == GWL_STYLE ? (LONG)w->style : i == GWL_EXSTYLE ? (LONG)w->ex : 0; }
LONG_PTR GetWindowLongPtrW(HWND h, int i) { W *w = Wd(h); if (!w) return 0; return i == GWLP_USERDATA ? w->ud : 0; }
LONG_PTR SetWindowLongPtrW(HWND h, int i, LONG_PTR v) { W *w = Wd(h); if (!w) return 0; if (i == GWLP_USERDATA) { LONG_PTR o = w->ud; w->ud = v; return o; } if (i == GWLP_WNDPROC) { LONG_PTR o = (LONG_PTR)w->proc; w->proc = (WNDPROC)v; return o; } return 0; }
ULONG_PTR GetClassLongPtrW(HWND h, int i) { return 0; }
static const char *app_titles[3] = { "Mozilla Firefox - Wine docs", "Super Game 2", "Notepad - notes.txt" };
int GetWindowTextW(HWND h, LPWSTR b, int n) { W *w = Wd(h); if (w) { lstrcpynW(b, w->text, n); return lstrlenW(b); } int i = (int)((size_t)h - 0x9001); if (i >= 0 && i < 3) { a2w(app_titles[i], b); return strlen(app_titles[i]); } b[0] = 0; return 0; }
BOOL SetWindowTextW(HWND h, LPCWSTR t) { W *w = Wd(h); if (w) lstrcpynW(w->text, t, 160); return 1; }
BOOL SetDlgItemTextW(HWND h, int id, LPCWSTR t) { for (int i = 0; i < nwins; i++) if (wins[i].parent == h && wins[i].id == (UINT_PTR)id) { lstrcpynW(wins[i].text, t, 160); return 1; } return 0; }
LRESULT SendMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp) { W *w = Wd(h); if (!w) return 0; return w->proc(h, m, wp, lp); }
LRESULT SendDlgItemMessageW(HWND h, int id, UINT m, WPARAM wp, LPARAM lp) { for (int i = 0; i < nwins; i++) if (wins[i].parent == h && wins[i].id == (UINT_PTR)id && wins[i].used) return wins[i].proc(HW(i), m, wp, lp); return 0; }
LRESULT SendMessageTimeoutW(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT fl, UINT to, DWORD_PTR *res) { int i = (int)((size_t)h - 0x9001); *res = (m == WM_GETICON && wp == ICON_SMALL2 && (i == 0 || i == 2)) ? 200 + i : 0; return 1; }
BOOL PostMessageW(HWND h, UINT m, WPARAM w, LPARAM l) { return 1; }
BOOL EnumWindows(WNDENUMPROC cb, LPARAM lp) { for (int i = 0; i < 3; i++) cb((HWND)(size_t)(0x9001 + i), lp); return 1; }
static BOOL en_child(HWND h, LPARAM lp) { return 1; } BOOL EnumChildWindows(HWND p, WNDENUMPROC cb, LPARAM lp) { for (int i = 0; i < nwins; i++) if (wins[i].parent == p && wins[i].used) cb(HW(i), lp); return 1; }
BOOL TrackMouseEvent(TRACKMOUSEEVENT *t) { return 1; }
POINT cursor = { -50, -50 }; BOOL GetCursorPos(POINT *p) { *p = cursor; return 1; }
int GetSystemMetrics(int i) { extern int SCR_W, SCR_H; return i == SM_CXSCREEN ? SCR_W : i == SM_CYSCREEN ? SCR_H : i == SM_CXDRAG ? 4 : 0; }
HCURSOR LoadCursorW(HINSTANCE i, LPCWSTR n) { return (HCURSOR)1; }
HMENU CreatePopupMenu(void) { return (HMENU)1; } BOOL AppendMenuW(HMENU m, UINT f, UINT_PTR id, LPCWSTR t) { return 1; } BOOL DestroyMenu(HMENU m) { return 1; }
int menu_cmd; UINT TrackPopupMenu(HMENU m, UINT f, int x, int y, int r, HWND w, const RECT *rc) { printf("   [menu at %d,%d -> cmd %d]\n", x, y, menu_cmd); return menu_cmd; }
BOOL AdjustWindowRectEx(RECT *r, DWORD s, BOOL m, DWORD e) { r->top -= 30; r->left -= 1; r->right += 1; r->bottom += 1; return 1; }

/* ---------- providers that live in other Wine files ---------- */
HICON shell_load_link_icon(const WCHAR *path, BOOL large) { char p[300]; w2a(path, p, 300); if (strcasestr(p, "Firefox") || strcasestr(p, "VLC") || strcasestr(p, "Visual Studio") || strcasestr(p, "Chrome") || strcasestr(p, "Blender")) return (HICON)(size_t)(150 + strlen(p) % 5); return NULL; }
void run_dialog(void) { printf("   [run dialog]\n"); } void shut_down(HWND h) { printf("   [shut down prompt]\n"); }
int tray_nb_displayed = 3; struct list tray_buttons = LIST_INIT(tray_buttons); HWND tray_hwnd;
void tray_get_info(struct tray_info *i) { i->window = tray_hwnd; i->icon_cx = 20; i->icon_cy = 20; i->nb_displayed = tray_nb_displayed; i->buttons = &tray_buttons; }
void tray_settings_changed(void) { printf("   [tray_settings_changed]\n"); taskbar_modern_apply(); }
