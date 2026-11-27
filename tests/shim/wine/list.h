#ifndef __WINE_WINE_LIST_H
#define __WINE_WINE_LIST_H
#include <stddef.h>
struct list { struct list *next; struct list *prev; };
#define LIST_INIT(list) { &(list), &(list) }
#define LIST_ENTRY(elem, type, field) ((type *)((char *)(elem) - offsetof(type, field)))
static inline void list_init(struct list *l) { l->next = l->prev = l; }
static inline struct list *list_next(const struct list *list, const struct list *elem) { struct list *ret = elem->next; return ret == list ? 0 : ret; }
static inline void list_add_before(struct list *elem, struct list *to_add) { to_add->next = elem; to_add->prev = elem->prev; elem->prev->next = to_add; elem->prev = to_add; }
static inline void list_add_after(struct list *elem, struct list *to_add) { to_add->next = elem->next; to_add->prev = elem; elem->next->prev = to_add; elem->next = to_add; }
static inline void list_add_head(struct list *list, struct list *elem) { list_add_after(list, elem); }
static inline void list_add_tail(struct list *list, struct list *elem) { list_add_before(list, elem); }
static inline void list_remove(struct list *elem) { elem->next->prev = elem->prev; elem->prev->next = elem->next; }
#define LIST_FOR_EACH_ENTRY(cursor, list, type, field) \
    for ((cursor) = LIST_ENTRY((list)->next, type, field); &(cursor)->field != (list); (cursor) = LIST_ENTRY((cursor)->field.next, type, field))
#endif
