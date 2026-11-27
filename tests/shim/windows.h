/* SYNTAX-CHECK SHIM: Win32 declarations written from the documented signatures. Not a real header. */
#ifndef SHIM_WINDOWS_H
#define SHIM_WINDOWS_H
#include <stddef.h>
#include <stdint.h>
#define WINAPI
#define CALLBACK
typedef int BOOL; typedef unsigned char BYTE; typedef unsigned short WORD; typedef unsigned int DWORD, UINT, ULONG;
typedef int INT, LONG; typedef unsigned long long ULONG_PTR, DWORD_PTR, UINT_PTR; typedef long long LONG_PTR, INT_PTR;
typedef UINT_PTR WPARAM; typedef LONG_PTR LPARAM, LRESULT; typedef unsigned short WCHAR; typedef const WCHAR *LPCWSTR; typedef WCHAR *LPWSTR;
typedef void *PVOID, *LPVOID, *HANDLE; typedef const void *LPCVOID;
#define DECLARE_HANDLE(n) typedef struct n##__ *n
DECLARE_HANDLE(HWND); DECLARE_HANDLE(HDC); DECLARE_HANDLE(HBITMAP); DECLARE_HANDLE(HBRUSH); DECLARE_HANDLE(HPEN); DECLARE_HANDLE(HFONT);
DECLARE_HANDLE(HICON); DECLARE_HANDLE(HMENU); DECLARE_HANDLE(HKEY); DECLARE_HANDLE(HRGN); DECLARE_HANDLE(HINSTANCE); DECLARE_HANDLE(HCURSOR);
typedef void *HGDIOBJ; typedef DWORD COLORREF; typedef WORD ATOM; typedef long long LONGLONG;
#define TRUE 1
#define FALSE 0
#define CONST const
#define MAX_PATH 260
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#ifndef min
#define min(a,b) (((a) < (b)) ? (a) : (b))
#define max(a,b) (((a) > (b)) ? (a) : (b))
#endif
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define MAKELONG(a,b) ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define MAKELPARAM(l,h) ((LPARAM)(DWORD)MAKELONG(l,h))
#define RGB(r,g,b) ((COLORREF)(((BYTE)(r)|((WORD)((BYTE)(g))<<8))|(((DWORD)(BYTE)(b))<<16)))
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)(((WORD)(c))>>8))
#define GetBValue(c) ((BYTE)((c)>>16))
#define CLR_INVALID 0xFFFFFFFF
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { LONG x, y; } POINT; typedef struct { LONG cx, cy; } SIZE;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgbReserved[32]; } PAINTSTRUCT;
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; } WNDCLASSW;
typedef struct { LPVOID lpCreateParams; HINSTANCE hInstance; HMENU hMenu; HWND hwndParent; int cy, cx, y, x; LONG style; LPCWSTR lpszName, lpszClass; DWORD dwExStyle; } CREATESTRUCTW;
typedef struct { DWORD cbSize, dwFlags; HWND hwndTrack; DWORD dwHoverTime; } TRACKMOUSEEVENT;
typedef struct { DWORD dwFileAttributes; DWORD ft[6]; DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1; WCHAR cFileName[260]; WCHAR cAlternateFileName[14]; } WIN32_FIND_DATAW;
typedef struct { HWND hwndFrom; UINT_PTR idFrom; UINT code; } NMHDR;
typedef BOOL (CALLBACK *WNDENUMPROC)(HWND, LPARAM);
#define __stdcall
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define ERROR_SUCCESS 0
#define ERROR_CLASS_ALREADY_EXISTS 1410
#define GENERIC_WRITE 0x40000000
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_DIRECTORY 0x10
/* registry */
#define HKEY_CURRENT_USER ((HKEY)(ULONG_PTR)0x80000001)
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define REG_DWORD 4
#define REG_MULTI_SZ 7
/* window messages & styles */
#define WM_CREATE 1
#define WM_DESTROY 2
#define WM_CLOSE 0x10
#define WM_ERASEBKGND 0x14
#define WM_PAINT 0xf
#define WM_NCCREATE 0x81
#define WM_NCDESTROY 0x82
#define WM_MOUSEACTIVATE 0x21
#define WM_ACTIVATE 6
#define WM_COMMAND 0x111
#define WM_NOTIFY 0x4e
#define WM_HSCROLL 0x114
#define WM_TIMER 0x113
#define WM_CHAR 0x102
#define WM_KEYDOWN 0x100
#define WM_SETFOCUS 7
#define WM_KILLFOCUS 8
#define WM_SETFONT 0x30
#define WM_GETICON 0x7f
#define WM_USER 0x400
#define WM_MOUSEMOVE 0x200
#define WM_LBUTTONDOWN 0x201
#define WM_LBUTTONUP 0x202
#define WM_RBUTTONUP 0x205
#define WM_MOUSEWHEEL 0x20a
#define WM_MOUSELEAVE 0x2a3
#define WM_CAPTURECHANGED 0x215
#define WM_CTLCOLOREDIT 0x133
#define WS_POPUP 0x80000000
#define WS_CHILD 0x40000000
#define WS_VISIBLE 0x10000000
#define WS_CAPTION 0xc00000
#define WS_SYSMENU 0x80000
#define WS_MINIMIZEBOX 0x20000
#define WS_CLIPCHILDREN 0x2000000
#define WS_CLIPSIBLINGS 0x4000000
#define WS_TABSTOP 0x10000
#define WS_GROUP 0x20000
#define WS_VSCROLL 0x200000
#define WS_EX_TOPMOST 8
#define WS_EX_TOOLWINDOW 0x80
#define WS_EX_NOACTIVATE 0x08000000
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_SHOWNORMAL 1
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define SWP_NOSIZE 1
#define SWP_NOMOVE 2
#define SWP_NOZORDER 4
#define SWP_NOACTIVATE 0x10
#define SWP_SHOWWINDOW 0x40
#define SWP_HIDEWINDOW 0x80
#define HWND_TOP ((HWND)0)
#define HWND_TOPMOST ((HWND)-1)
#define HWND_NOTOPMOST ((HWND)-2)
#define MA_NOACTIVATE 3
#define GWLP_USERDATA (-21)
#define GWLP_WNDPROC (-4)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GA_ROOTOWNER 3
#define GW_OWNER 4
#define GCLP_HICON (-14)
#define GCLP_HICONSM (-34)
#define ICON_SMALL 0
#define ICON_BIG 1
#define ICON_SMALL2 2
#define SMTO_ABORTIFHUNG 2
#define SMTO_BLOCK 1
#define TME_LEAVE 2
#define MK_LBUTTON 1
#define WA_INACTIVE 0
#define WHEEL_DELTA 120
#define VK_RETURN 0x0d
#define VK_ESCAPE 0x1b
#define VK_UP 0x26
#define VK_DOWN 0x28
#define EN_CHANGE 0x300
#define EM_SETLIMITTEXT 0xc5
#define ES_AUTOHSCROLL 0x80
#define SS_LEFT 0
#define SS_NOPREFIX 0x80
#define BS_PUSHBUTTON 0
#define BS_DEFPUSHBUTTON 1
#define BS_AUTOCHECKBOX 3
#define BS_AUTORADIOBUTTON 9
#define BS_MULTILINE 0x2000
#define BM_GETCHECK 0xf0
#define BM_SETCHECK 0xf1
#define BM_SETSTYLE 0xf4
#define BN_CLICKED 0
#define BST_CHECKED 1
#define BST_UNCHECKED 0
#define CBS_DROPDOWNLIST 3
#define CB_ADDSTRING 0x143
#define CB_SETCURSEL 0x14e
#define CB_GETCURSEL 0x147
#define CB_ERR (-1)
#define CBN_SELCHANGE 1
#define IDC_ARROW ((LPCWSTR)(ULONG_PTR)32512)
#define MF_STRING 0
#define MF_SEPARATOR 0x800
#define MF_CHECKED 8
#define TPM_RIGHTBUTTON 2
#define TPM_RETURNCMD 0x100
#define TPM_TOPALIGN 0
#define TPM_BOTTOMALIGN 0x20
#define COLOR_BACKGROUND 1
#define COLOR_ACTIVECAPTION 2
#define COLOR_INACTIVECAPTION 3
#define COLOR_ACTIVEBORDER 10
#define COLOR_INACTIVEBORDER 11
#define COLOR_CAPTIONTEXT 9
#define COLOR_INACTIVECAPTIONTEXT 19
#define COLOR_GRADIENTACTIVECAPTION 27
#define COLOR_GRADIENTINACTIVECAPTION 28
#define COLOR_BTNFACE 15
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_CXDRAG 68
#define SPI_SETWORKAREA 47
#define SPI_SETGRADIENTCAPTIONS 0x1009
#define SPIF_SENDCHANGE 2
#define TIME_NOSECONDS 2
#define TIME_FORCE24HOURFORMAT 8
#define TIME_NOTIMEMARKER 4
#define DATE_SHORTDATE 1
#define LOCALE_USER_DEFAULT 0x400
/* gdi */
#define PS_SOLID 0
#define NULL_BRUSH 5
#define NULL_PEN 8
#define TRANSPARENT 1
#define FW_NORMAL 400
#define FW_SEMIBOLD 600
#define DEFAULT_CHARSET 1
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define ANTIALIASED_QUALITY 4
#define DEFAULT_PITCH 0
#define FF_DONTCARE 0
#define LOGPIXELSY 90
#define DI_NORMAL 3
#define SRCCOPY 0x00CC0020
#define DT_LEFT 0
#define DT_CENTER 1
#define DT_RIGHT 2
#define DT_VCENTER 4
#define DT_BOTTOM 8
#define DT_TOP 0
#define DT_WORDBREAK 0x10
#define DT_SINGLELINE 0x20
#define DT_NOPREFIX 0x800
#define DT_EDITCONTROL 0x2000
#define DT_END_ELLIPSIS 0x8000
/* functions */
LONG RegOpenKeyExW(HKEY, LPCWSTR, DWORD, DWORD, HKEY *);
LONG RegCreateKeyExW(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, DWORD, void *, HKEY *, DWORD *);
LONG RegQueryValueExW(HKEY, LPCWSTR, DWORD *, DWORD *, BYTE *, DWORD *);
LONG RegSetValueExW(HKEY, LPCWSTR, DWORD, DWORD, const BYTE *, DWORD);
LONG RegCloseKey(HKEY);
DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
UINT GetWindowsDirectoryW(LPWSTR, UINT);
LPWSTR lstrcatW(LPWSTR, LPCWSTR); LPWSTR lstrcpyW(LPWSTR, LPCWSTR); LPWSTR lstrcpynW(LPWSTR, LPCWSTR, int); int lstrlenW(LPCWSTR);
int lstrcmpW(LPCWSTR, LPCWSTR); int lstrcmpiW(LPCWSTR, LPCWSTR);
HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL WriteFile(HANDLE, LPCVOID, DWORD, DWORD *, void *); BOOL CloseHandle(HANDLE);
DWORD GetLastError(void); void GetLocalTime(SYSTEMTIME *); DWORD GetTickCount(void);
int GetTimeFormatW(DWORD, DWORD, const SYSTEMTIME *, LPCWSTR, LPWSTR, int);
int GetDateFormatW(DWORD, DWORD, const SYSTEMTIME *, LPCWSTR, LPWSTR, int);
int MulDiv(int, int, int);
HANDLE FindFirstFileW(LPCWSTR, WIN32_FIND_DATAW *); BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW *); BOOL FindClose(HANDLE);
DWORD SearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR *);
HDC GetDC(HWND); int ReleaseDC(HWND, HDC); int GetDeviceCaps(HDC, int);
HFONT CreateFontW(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,LPCWSTR);
HBRUSH CreateSolidBrush(COLORREF); HPEN CreatePen(int, int, COLORREF); BOOL DeleteObject(void *); HGDIOBJ GetStockObject(int);
HGDIOBJ SelectObject(HDC, void *); HDC CreateCompatibleDC(HDC); HBITMAP CreateCompatibleBitmap(HDC, int, int); BOOL DeleteDC(HDC);
BOOL BitBlt(HDC,int,int,int,int,HDC,int,int,DWORD);
BOOL RoundRect(HDC,int,int,int,int,int,int); BOOL Rectangle(HDC,int,int,int,int); BOOL Ellipse(HDC,int,int,int,int);
BOOL MoveToEx(HDC,int,int,POINT *); BOOL LineTo(HDC,int,int);
int SetBkMode(HDC,int); COLORREF SetTextColor(HDC,COLORREF); COLORREF SetBkColor(HDC,COLORREF);
int DrawTextW(HDC, LPCWSTR, int, RECT *, UINT);
BOOL GetTextExtentPoint32W(HDC, LPCWSTR, int, SIZE *);
int IntersectClipRect(HDC,int,int,int,int); int SelectClipRgn(HDC, HRGN);
int FillRect(HDC, const RECT *, HBRUSH);
BOOL SetRect(RECT *,int,int,int,int); BOOL OffsetRect(RECT *,int,int); BOOL InflateRect(RECT *,int,int);
BOOL PtInRect(const RECT *, POINT); BOOL UnionRect(RECT *, const RECT *, const RECT *); BOOL IntersectRect(RECT *, const RECT *, const RECT *);
BOOL DrawIconEx(HDC,int,int,HICON,int,int,UINT,HBRUSH,UINT); BOOL DestroyIcon(HICON);
BOOL IsCharAlphaNumericW(WCHAR); BOOL IsCharAlphaW(WCHAR); LPWSTR CharUpperW(LPWSTR); LPWSTR CharLowerW(LPWSTR);
HWND CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int,int,int,int, HWND, HMENU, HINSTANCE, LPVOID);
#define CreateWindowW(c,n,s,x,y,w,h,p,m,i,l) CreateWindowExW(0,c,n,s,x,y,w,h,p,m,i,l)
ATOM RegisterClassW(const WNDCLASSW *); LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
BOOL DestroyWindow(HWND); BOOL ShowWindow(HWND, int); BOOL ShowWindowAsync(HWND, int); BOOL IsWindow(HWND); BOOL IsWindowVisible(HWND); BOOL IsIconic(HWND);
BOOL SetWindowPos(HWND, HWND, int,int,int,int, UINT); BOOL MoveWindow(HWND,int,int,int,int,BOOL);
BOOL GetClientRect(HWND, RECT *); BOOL GetWindowRect(HWND, RECT *); BOOL ClientToScreen(HWND, POINT *); BOOL ScreenToClient(HWND, POINT *);
int MapWindowPoints(HWND, HWND, POINT *, UINT);
BOOL InvalidateRect(HWND, const RECT *, BOOL); BOOL ValidateRect(HWND, const RECT *);
HDC BeginPaint(HWND, PAINTSTRUCT *); BOOL EndPaint(HWND, const PAINTSTRUCT *);
int wsprintfW(LPWSTR, LPCWSTR, ...);
UINT_PTR SetTimer(HWND, UINT_PTR, UINT, void *); BOOL KillTimer(HWND, UINT_PTR);
HWND SetCapture(HWND); BOOL ReleaseCapture(void); HWND GetCapture(void);
HWND SetFocus(HWND); HWND GetFocus(void); BOOL SetForegroundWindow(HWND); HWND GetForegroundWindow(void); HWND GetAncestor(HWND, UINT);
HWND GetWindow(HWND, UINT); HWND GetDesktopWindow(void);
LONG GetWindowLongW(HWND, int); LONG_PTR GetWindowLongPtrW(HWND, int); LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR);
ULONG_PTR GetClassLongPtrW(HWND, int);
int GetWindowTextW(HWND, LPWSTR, int); BOOL SetWindowTextW(HWND, LPCWSTR);
LRESULT SendMessageW(HWND, UINT, WPARAM, LPARAM); LRESULT SendDlgItemMessageW(HWND, int, UINT, WPARAM, LPARAM);
LRESULT SendMessageTimeoutW(HWND, UINT, WPARAM, LPARAM, UINT, UINT, DWORD_PTR *);
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM); BOOL SetDlgItemTextW(HWND, int, LPCWSTR);
LRESULT CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);
BOOL EnumWindows(WNDENUMPROC, LPARAM); BOOL EnumChildWindows(HWND, WNDENUMPROC, LPARAM);
BOOL TrackMouseEvent(TRACKMOUSEEVENT *); BOOL GetCursorPos(POINT *);
int GetSystemMetrics(int); HCURSOR LoadCursorW(HINSTANCE, LPCWSTR);
HMENU CreatePopupMenu(void); BOOL AppendMenuW(HMENU, UINT, UINT_PTR, LPCWSTR); BOOL DestroyMenu(HMENU);
UINT TrackPopupMenu(HMENU, UINT, int, int, int, HWND, const RECT *);
BOOL SetSysColors(int, const INT *, const COLORREF *); BOOL SystemParametersInfoW(UINT, UINT, void *, UINT);
BOOL AdjustWindowRectEx(RECT *, DWORD, BOOL, DWORD);
#endif
