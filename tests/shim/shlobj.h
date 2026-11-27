#include "windows.h"
#define CSIDL_PROGRAMS 2
#define CSIDL_COMMON_PROGRAMS 0x17
BOOL SHGetSpecialFolderPathW(HWND, LPWSTR, int, BOOL);
