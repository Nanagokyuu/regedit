/* 主窗口：菜单栏 + 左右分栏（文件树 | 配置项面板）+ 状态栏 */
#ifndef LR_UI_MAIN_WINDOW_H
#define LR_UI_MAIN_WINDOW_H

#include <gtk/gtk.h>
#include "ui/tree_pane.h"
#include "ui/value_pane.h"

typedef struct _LrMainWindow LrMainWindow;

LrMainWindow *lr_main_window_new(void);
GtkWidget *lr_main_window_get_window(LrMainWindow *self);
void lr_main_window_free(LrMainWindow *self);

/* 从 /run 会话状态恢复窗口大小、位置与上次路径 */
void lr_main_window_restore_state(LrMainWindow *self);

/* 直接打开指定文件（或定位到目录）：供命令行 / 外部调用 */
void lr_main_window_open_file(LrMainWindow *self, const char *path);

/* ===== 原生 macOS 菜单栏动作桥（menubar.m 调用） ===== */
void lr_main_window_export_activate(LrMainWindow *self);
void lr_main_window_save_activate(LrMainWindow *self);
void lr_main_window_copy_name_activate(LrMainWindow *self);
void lr_main_window_refresh_activate(LrMainWindow *self);
void lr_main_window_about_activate(LrMainWindow *self);
void lr_main_window_quit_activate(LrMainWindow *self);
void lr_main_window_add_favorite(LrMainWindow *self);
void lr_main_window_remove_favorite(LrMainWindow *self);
void lr_main_window_open_favorite(LrMainWindow *self, const char *name);
/* 收藏夹名称列表（GList* of gchar*，调用者 g_list_free_full(list, g_free)） */
GList *lr_main_window_favorites_list(void);

#endif /* LR_UI_MAIN_WINDOW_H */
