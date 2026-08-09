#ifndef LR_CORE_WRITER_H
#define LR_CORE_WRITER_H

#include <glib.h>
#include "core/value.h"

/*
 * 根据 items 的原始行与当前编辑状态（data / enabled）渲染出新的文件内容，
 * 保留原始缩进、引号、行内注释与注释前缀。
 * 跳过无法写回的 item（raw_line == NULL，如新建/树形项）并计入 *skipped。
 * 成功返回新内容（调用者 g_free）；没有可写回项时返回 NULL。
 */
gchar *lr_render_items_text(const char *content, GPtrArray *items,
                            guint *skipped);

/*
 * 写回文件：
 *   1. 先写 <path>.bak 备份；
 *   2. 普通写失败（权限不足等）时走 sudo 提权流程（osascript 管理员授权对话框）；
 *   3. sudo 仅允许写入三个根目录（/etc、~/Library/Preferences、
 *      /Library/Preferences）内的普通文件（非符号链接）。
 * 成功返回 TRUE，失败时 *err 描述原因。
 */
gboolean lr_write_config_file(const char *path, const char *content,
                              GError **err);

/* 判断路径是否允许 sudo 提权写入（三个根目录内的普通文件、非符号链接） */
gboolean lr_path_allows_admin_write(const char *path);

#endif /* LR_CORE_WRITER_H */
