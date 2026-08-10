#ifndef LR_UI_NATIVE_H
#define LR_UI_NATIVE_H

#include <gtk/gtk.h>

/* macOS 原生系统图标（NSWorkspace/NSImage → GdkPixbuf）。
 * 返回新引用，调用者须 g_object_unref；失败返回 NULL。
 * 内部按 2x 渲染再缩放到 size，保证 Retina 下清晰。 */
GdkPixbuf *lr_native_folder_icon(gint size);
GdkPixbuf *lr_native_document_icon(gint size);
/* 本机机型图标：按 hw.model 从系统图标库加载对应机型（如 MacBook Pro 显示
 * MacBook Pro 图标）；匹配不到回退通用电脑图标 */
GdkPixbuf *lr_native_machine_icon(gint size);

#endif /* LR_UI_NATIVE_H */
