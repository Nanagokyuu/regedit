#ifndef LR_UI_ACCENT_H
#define LR_UI_ACCENT_H

/* 让 GTK 界面跟随 macOS 系统强调色：安装全局 CSS 并定时监听变化。
 * 须在 GTK 初始化后调用一次（仅 macOS 平台）。 */
void lr_accent_init(void);

#endif /* LR_UI_ACCENT_H */
