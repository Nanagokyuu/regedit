#include "ui/accent.h"

#import <AppKit/AppKit.h>

#include <gtk/gtk.h>
#include <string.h>

/* 读取系统强调色（sRGB 分量）；无法解析时回退为系统蓝 #007AFF */
static void
system_accent_rgb(double rgb[3])
{
    @autoreleasepool
    {
        NSColor *accent = [NSColor controlAccentColor];
        NSColor *conv = [accent colorUsingColorSpace:NSColorSpace.sRGBColorSpace];

        if (conv != nil)
        {
            rgb[0] = conv.redComponent;
            rgb[1] = conv.greenComponent;
            rgb[2] = conv.blueComponent;
        }
        else
        {
            rgb[0] = 0.0;
            rgb[1] = 0.478;
            rgb[2] = 1.0;
        }
    }
}

/* 依据亮度选择前景色（白/黑），保证在强调色上的可读性 */
static const char *
foreground_for(double r, double g, double b)
{
    double lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    return lum > 0.6 ? "#000000" : "#ffffff";
}

static GtkCssProvider *g_provider;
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

    /* 颜色变化时输出一行便于验证 */
    if (strcmp(g_last, accent) != 0)
    {
        g_print("强调色: %s\n", accent);
        g_strlcpy(g_last, accent, sizeof(g_last));
    }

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
    GdkScreen *screen;

    if (inited)
        return;
    inited = TRUE;

    g_provider = gtk_css_provider_new();
    screen = gdk_screen_get_default();
    if (screen != NULL)
    {
        gtk_style_context_add_provider_for_screen(
            screen, GTK_STYLE_PROVIDER(g_provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    apply_accent();
    g_timeout_add(2000, accent_watch_cb, NULL);
}
