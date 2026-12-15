#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PK_MENU_CAPACITY 36
#define PK_CATEGORY_COUNT 7
typedef struct { char id[40]; char name[64]; const void *icon; } AppMenuEntry_t;
typedef struct {
    AppMenuEntry_t entries[PK_MENU_CAPACITY];
    int count, category;
    bool inside;
    int focus[PK_CATEGORY_COUNT];
    char remembered[PK_CATEGORY_COUNT][40];
    char pending[40];
} pk_menu_t;
const char *pk_category_name(int category);
int pk_category_for(const char *id);
int pk_menu_count(const pk_menu_t *m);
int pk_menu_entry_index(const pk_menu_t *m, int ordinal);
int pk_menu_focus(const pk_menu_t *m);
void pk_menu_load(pk_menu_t *m, const AppMenuEntry_t *entries, int count);
void pk_menu_move(pk_menu_t *m, int delta);
void pk_menu_activate(pk_menu_t *m, int ordinal);
bool pk_menu_back(pk_menu_t *m); /* true means return Home */
#ifdef __cplusplus
}
#endif
