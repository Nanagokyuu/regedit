/* 右侧配置项面板：解析后的配置项表格，或文本兜底视图 */
#ifndef LR_UI_VALUE_PANE_H
#define LR_UI_VALUE_PANE_H

#include <gtk/gtk.h>

typedef struct _LrValuePane LrValuePane;

LrValuePane *lr_value_pane_new(void);

/* 获取面板顶层 widget（GtkStack） */
GtkWidget *lr_value_pane_get_widget(LrValuePane *self);

/* 加载并展示一个配置文件（自动检测格式；不支持则文本兜底） */
void lr_value_pane_load_file(LrValuePane *self, const char *path);

/* 保存当前表格编辑到磁盘：自动备份 <path>.bak，权限不足时经 sudo 提权
 * （osascript 管理员授权对话框）。成功返回 TRUE；
 * notice 非 NULL 时输出「未写盘项」提示（如新建行），需调用者 g_free；
 * 失败时 *err 描述原因。 */
gboolean lr_value_pane_save(LrValuePane *self, char **notice, GError **err);

/* 当前已加载配置文件的路径（无可保存文件时返回 NULL） */
const char *lr_value_pane_get_path(LrValuePane *self);

/* 清空为占位视图 */
void lr_value_pane_clear(LrValuePane *self);

void lr_value_pane_free(LrValuePane *self);

#endif /* LR_UI_VALUE_PANE_H */
