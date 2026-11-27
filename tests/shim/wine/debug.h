#ifndef __WINE_WINE_DEBUG_H
#define __WINE_WINE_DEBUG_H
#define WINE_DEFAULT_DEBUG_CHANNEL(x) typedef int dbg_##x##_t
#define TRACE(...) ((void)0)
#define WARN(...)  ((void)0)
#define ERR(...)   ((void)0)
#define FIXME(...) ((void)0)
#endif
