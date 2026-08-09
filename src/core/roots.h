#ifndef LR_CORE_ROOTS_H
#define LR_CORE_ROOTS_H

#include <glib.h>

/* 注册表根键 → macOS 实际配置目录的映射 */

/* HKEY_LOCAL_MACHINE：系统级配置（/etc）。返回静态字符串。 */
const char *lr_root_system(void);

/* HKEY_CURRENT_USER：用户级配置（~/Library/Preferences，含大量 plist/XML）。
 * 返回新分配的路径，调用者须 g_free。 */
char *lr_root_user(void);

/* HKEY_SYSTEM_BOOT：引导/系统级偏好目录（macOS 无 /boot，映射到
 * /Library/Preferences）。返回静态字符串。 */
const char *lr_root_boot(void);

#endif
