/* TinyKernel - intrusive doubly linked list */
#pragma once

#include <tk/compiler.h>
#include <tk/types.h>

struct list_node {
    struct list_node *prev;
    struct list_node *next;
};

#define LIST_INITIAL_VALUE(list) { &(list), &(list) }
#define LIST_INITIAL_CLEARED_VALUE { NULL, NULL }

static inline void list_initialize(struct list_node *list) {
    list->prev = list->next = list;
}

static inline void list_clear_node(struct list_node *item) {
    item->prev = item->next = NULL;
}

static inline bool list_in_list(const struct list_node *item) {
    return item->prev != NULL || item->next != NULL;
}

static inline void list_add_head(struct list_node *list, struct list_node *item) {
    item->next = list->next;
    item->prev = list;
    list->next->prev = item;
    list->next = item;
}
#define list_add_after(entry, new_entry) list_add_head(entry, new_entry)

static inline void list_add_tail(struct list_node *list, struct list_node *item) {
    item->prev = list->prev;
    item->next = list;
    list->prev->next = item;
    list->prev = item;
}
#define list_add_before(entry, new_entry) list_add_tail(entry, new_entry)

static inline void list_delete(struct list_node *item) {
    item->next->prev = item->prev;
    item->prev->next = item->next;
    item->prev = item->next = NULL;
}

static inline bool list_is_empty(const struct list_node *list) {
    return list->next == list;
}

static inline struct list_node *list_peek_head(struct list_node *list) {
    return (list->next != list) ? list->next : NULL;
}

static inline struct list_node *list_peek_tail(struct list_node *list) {
    return (list->prev != list) ? list->prev : NULL;
}

static inline struct list_node *list_remove_head(struct list_node *list) {
    struct list_node *item = list_peek_head(list);
    if (item)
        list_delete(item);
    return item;
}

static inline struct list_node *list_next(struct list_node *list, struct list_node *item) {
    return (item->next != list) ? item->next : NULL;
}

static inline size_t list_length(const struct list_node *list) {
    size_t n = 0;
    for (const struct list_node *i = list->next; i != list; i = i->next)
        n++;
    return n;
}

#define list_peek_head_type(list, type, element) ({ \
    struct list_node *__n = list_peek_head(list); \
    __n ? containerof(__n, type, element) : (type *)NULL; })

#define list_remove_head_type(list, type, element) ({ \
    struct list_node *__n = list_remove_head(list); \
    __n ? containerof(__n, type, element) : (type *)NULL; })

#define list_for_every(list, node) \
    for (node = (list)->next; node != (list); node = node->next)

#define list_for_every_safe(list, node, temp) \
    for (node = (list)->next, temp = node->next; node != (list); node = temp, temp = node->next)

#define list_for_every_entry(list, entry, type, member) \
    for ((entry) = containerof((list)->next, type, member); \
         &(entry)->member != (list); \
         (entry) = containerof((entry)->member.next, type, member))

#define list_for_every_entry_safe(list, entry, temp, type, member) \
    for (entry = containerof((list)->next, type, member), \
         temp = containerof((entry)->member.next, type, member); \
         &(entry)->member != (list); \
         entry = temp, temp = containerof((temp)->member.next, type, member))
