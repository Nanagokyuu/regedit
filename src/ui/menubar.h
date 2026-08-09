#ifndef LR_UI_MENUBAR_H
#define LR_UI_MENUBAR_H

#include "ui/main_window.h"

/* 安装 macOS 系统菜单栏（屏幕顶部），与应用内 GTK 菜单栏共存。
 * 须在窗口创建后调用一次。 */
void lr_menubar_install(LrMainWindow *mw);

#endif /* LR_UI_MENUBAR_H */
