#include "ui/accent.h"

#import <AppKit/AppKit.h>
#import <CoreFoundation/CoreFoundation.h>

#include <gtk/gtk.h>
#include <string.h>

/* 读取系统强调色（sRGB 分量）。
 * 直接查询 Apple Global Domain 的 AppleAccentColor 键：
 * NSColor.controlAccentColor 会在进程内缓存，运行时修改强调色感知不到。 */
static void
system_accent_rgb(double rgb[3])
{
    CFPropertyListRef val = CFPreferencesCopyValue(
        CFSTR("AppleAccentColor"), kCFPreferencesAnyApplication,
        kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

    if (val == NULL)
    {
        /* 未设置 = 多彩，默认取系统蓝 */
        rgb[0] = 0.0;
        rgb[1] = 0.478;
        rgb[2] = 1.0;
        return;
    }
    if (CFGetTypeID(val) != CFNumberGetTypeID())
    {
        CFRelease(val);
        rgb[0] = 0.0;
        rgb[1] = 0.478;
        rgb[2] = 1.0;
        return;
    }
    {
        int code = 0;
        CFNumberGetValue(val, kCFNumberIntType, &code);
        switch (code)
        {
    case -1: /* 石墨灰 */
        rgb[0] = 0.682;
        rgb[1] = 0.682;
        rgb[2] = 0.686;
        break;
    case 0: /* 红 */
        rgb[0] = 1.0;
        rgb[1] = 0.271;
        rgb[2] = 0.227;
        break;
    case 1: /* 橙 */
        rgb[0] = 1.0;
        rgb[1] = 0.584;
        rgb[2] = 0.0;
        break;
    case 2: /* 黄 */
        rgb[0] = 1.0;
        rgb[1] = 0.8;
        rgb[2] = 0.0;
        break;
    case 3: /* 绿 */
        rgb[0] = 0.204;
        rgb[1] = 0.78;
        rgb[2] = 0.349;
        break;
    case 4: /* 蓝 */
        rgb[0] = 0.0;
        rgb[1] = 0.478;
        rgb[2] = 1.0;
        break;
    case 5: /* 紫 */
        rgb[0] = 0.686;
        rgb[1] = 0.322;
        rgb[2] = 0.871;
        break;
    case 6: /* 粉 */
        rgb[0] = 1.0;
        rgb[1] = 0.176;
        rgb[2] = 0.333;
        break;
    default:
        rgb[0] = 0.0;
        rgb[1] = 0.478;
        rgb[2] = 1.0;
        break;
        }
    }
    CFRelease(val);
}

/* 依据亮度选择前景色（白/黑），保证在强调色上的可读性 */
static const char *
foreground_for(double r, double g, double b)
{
    double lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    return lum > 0.6 ? "#000000" : "#ffffff";
}

static GtkCssProvider *g_provider;
static GdkScreen *g_screen;
static char g_last[8];

static void
apply_accent(void)
{
    double rgb[3];
    gchar *accent;
    const char *fg;
    gchar *css;

    system_accent_rgb(rgb);
    accent = g_strdup_printf("#%02x%02x%02x", (gint)(rgb[0] * 255.0),
                             (gint)(rgb[1] * 255.0), (gint)(rgb[2] * 255.0));
    fg = foreground_for(rgb[0], rgb[1], rgb[2]);

    /* 颜色未变化：跳过（避免每 2 秒全量重绘） */
    if (strcmp(g_last, accent) == 0)
    {
        g_free(accent);
        return;
    }
    g_print("强调色: %s\n", accent);
    g_strlcpy(g_last, accent, sizeof(g_last));

    css = g_strdup_printf(
        "selection { background-color: %s; color: %s; }\n"
        "treeview.view:selected, treeview.view:selected:focus {"
        " background-color: %s; color: %s; }\n"
        "treeview.view:hover { background-color: alpha(%s, 0.12); }\n"
        "button:active, button:checked, button.suggested-action {"
        " background-image: none; background-color: %s;"
        " color: %s; border-color: %s; }\n"
        "menuitem:hover, menuitem:selected { background-color: %s;"
        " color: %s; }\n"
        "check:checked, radio:checked { color: %s; }\n"
        "switch:checked { background-color: %s; border-color: %s; }\n"
        "entry:focus, spinbutton:focus { border-color: %s; }\n"
        "scale highlight { background-color: %s; }\n"
        "*:link { color: %s; }\n",
        accent, fg, accent, fg, accent, accent, fg, accent, accent, fg,
        accent, accent, accent, accent, accent, accent);
    g_free(accent);

    gtk_css_provider_load_from_data(g_provider, css, -1, NULL);
    g_free(css);

    /* 强制全部组件重新解析样式，使颜色变化立即生效（否则要等重启） */
    if (g_screen != NULL)
        gtk_style_context_reset_widgets(g_screen);
}

/* 定时轮询强调色，避免依赖 NSNotificationCenter 与 GTK 主循环的集成细节 */
static gboolean
accent_watch_cb(gpointer user_data)
{
    (void)user_data;
    apply_accent();
    return G_SOURCE_CONTINUE;
}

void
lr_accent_init(void)
{
    static gboolean inited = FALSE;

    if (inited)
        return;
    inited = TRUE;

    g_provider = gtk_css_provider_new();
    g_screen = gdk_screen_get_default();
    if (g_screen != NULL)
    {
        gtk_style_context_add_provider_for_screen(
            g_screen, GTK_STYLE_PROVIDER(g_provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    apply_accent();
    g_timeout_add(2000, accent_watch_cb, NULL);
}
