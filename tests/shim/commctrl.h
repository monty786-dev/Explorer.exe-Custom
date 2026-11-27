#include "windows.h"
#define TRACKBAR_CLASSW L"msctls_trackbar32"
#define WC_TABCONTROLW L"SysTabControl32"
#define TBM_GETPOS (WM_USER)
#define TBM_SETPOS (WM_USER+5)
#define TBM_SETRANGE (WM_USER+6)
#define TBM_SETTICFREQ (WM_USER+20)
#define TBM_SETPAGESIZE (WM_USER+21)
#define TBS_HORZ 0
#define TBS_AUTOTICKS 1
#define TB_LINEUP 0
#define TB_LINEDOWN 1
#define TB_PAGEUP 2
#define TB_PAGEDOWN 3
#define TB_THUMBPOSITION 4
#define TB_ENDTRACK 8
#define TCIF_TEXT 1
#define TCM_INSERTITEMW 0x133e
#define TCM_GETCURSEL 0x130b
#define TCN_SELCHANGE (-551)
#define ICC_BAR_CLASSES 4
#define ICC_TAB_CLASSES 8
typedef struct { DWORD mask, dwState, dwStateMask; LPWSTR pszText; int cchTextMax, iImage; LPARAM lParam; } TCITEMW;
typedef struct { DWORD dwSize, dwICC; } INITCOMMONCONTROLSEX;
BOOL InitCommonControlsEx(const INITCOMMONCONTROLSEX *);
