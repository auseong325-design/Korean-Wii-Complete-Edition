#ifndef KWCE_UI_H
#define KWCE_UI_H
#include <gccore.h>

enum { K_NONE, K_UP, K_DOWN, K_A, K_B, K_INSTALL, K_RESTORE, K_ALL, K_DISC, K_EXIT, K_SYS,
       K_LEFT, K_RIGHT, K_PREV, K_NEXT, K_INFO, K_ITEM = 100 };

int ui_init(GXRModeObj *mode, const char *version);
void ui_begin(const char *title, const char *right);
void ui_caption(int y, const char *text);
void ui_tile(int x, int y, int icon, const char *name, const char *status, int selected, int key);
void ui_option(int y, const char *label, const char *shortcut, int selected, int key);
void ui_button(int x, int width, const char *label, int key);
void ui_pages(int page, int total);
void ui_show(void);
int ui_pointer(int x, int y);
void ui_log_reset(const char *title);
void ui_log_append(const char *text);
void ui_log_show(const char *left, int leftkey, const char *right, int rightkey);
int ui_scroll(int lines);
#endif
