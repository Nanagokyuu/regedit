#include "core/roots.h"

const char *
lr_root_system(void)
{
    return "/etc";
}

char *
lr_root_user(void)
{
    /* macOS：用户级配置即用户偏好设置目录（含大量 plist/XML） */
    return g_build_filename(g_get_home_dir(), "Library", "Preferences", NULL);
}

const char *
lr_root_boot(void)
{
    /* macOS 没有 /boot，映射到系统级偏好设置目录 */
    return "/Library/Preferences";
}
