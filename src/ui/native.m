#include "ui/native.h"

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <gio/gio.h>
#include <sys/sysctl.h>

/* 从 NSImage 生成指定尺寸的 GdkPixbuf（2x 渲染再缩放，Retina 清晰） */
static GdkPixbuf *
pixbuf_from_nsimage(NSImage *image, gint size)
{
    GdkPixbuf *pb = NULL;

    if (image == nil)
        return NULL;

    @autoreleasepool
    {
        gint px = size * 2;
        NSImage *render = [[NSImage alloc] initWithSize:NSMakeSize(px, px)];
        NSBitmapImageRep *rep;
        NSData *png;
        GdkPixbufLoader *loader;

        [render lockFocus];
        [image drawInRect:NSMakeRect(0, 0, px, px)
                 fromRect:NSZeroRect
                operation:NSCompositingOperationSourceOver
                 fraction:1.0];
        [render unlockFocus];

        rep = [NSBitmapImageRep imageRepWithData:[render TIFFRepresentation]];
        png = [rep representationUsingType:NSBitmapImageFileTypePNG
                                properties:@{}];
        if (png == nil)
            return NULL;

        loader = gdk_pixbuf_loader_new();
        gdk_pixbuf_loader_write(loader, (const guchar *)[png bytes],
                                (gsize)[png length], NULL);
        gdk_pixbuf_loader_close(loader, NULL);
        pb = gdk_pixbuf_loader_get_pixbuf(loader);
        if (pb != NULL)
            g_object_ref(pb);
        g_object_unref(loader);
    }

    if (pb == NULL)
        return NULL;
    {
        GdkPixbuf *scaled = gdk_pixbuf_scale_simple(pb, size, size,
                                                    GDK_INTERP_BILINEAR);
        g_object_unref(pb);
        return scaled;
    }
}

GdkPixbuf *
lr_native_folder_icon(gint size)
{
    NSImage *image = [[NSWorkspace sharedWorkspace]
        iconForContentType:UTTypeFolder];
    return pixbuf_from_nsimage(image, size);
}

GdkPixbuf *
lr_native_document_icon(gint size)
{
    NSImage *image = [[NSWorkspace sharedWorkspace]
        iconForContentType:UTTypePlainText];
    return pixbuf_from_nsimage(image, size);
}

/* 家族 → 候选图标名（按优先级；不同系统版本存在性不同，
 * 新系统多为带年代/颜色后缀的型号图标，旧系统有家族通用名）。
 * 取实际存在的第一个，全部缺失返回 NULL（调用方回退通用电脑图标） */
static const char *
pick_family_icns(const char *const candidates[3])
{
    guint i;

    for (i = 0; candidates[i] != NULL; i++)
    {
        gchar *path = g_build_filename(
            "/System/Library/CoreServices/CoreTypes.bundle",
            "Contents", "Resources", candidates[i], NULL);
        gboolean ok = g_file_test(path, G_FILE_TEST_EXISTS);
        g_free(path);
        if (ok)
            return candidates[i];
    }
    return NULL;
}

GdkPixbuf *
lr_native_machine_icon(gint size)
{
    char model[64] = {0};
    size_t len = sizeof(model);
    static const struct { const char *prefix; const char *cands[3]; } fam[] = {
        { "MacBookPro", { "com.apple.macbookpro-16-2021-space-gray.icns",
                          "com.apple.macbookpro.icns", NULL } },
        { "MacBookAir", { "com.apple.macbookair.icns", NULL, NULL } },
        { "MacBook",    { "com.apple.macbook.icns", NULL, NULL } },
        { "iMac",       { "com.apple.imac-2021-silver.icns",
                          "com.apple.imac.icns", NULL } },
        { "Macmini",    { "com.apple.macmini.icns", NULL, NULL } },
        { "MacPro",     { "com.apple.macpro.icns", NULL, NULL } },
        { "MacStudio",  { "com.apple.macstudio.icns", NULL, NULL } },
    };
    /* Apple Silicon 型号标识（MacNN,N，无家族前缀）→ 家族；
     * 未收录的新型号回退通用电脑图标 */
    static const struct { const char *id; const char *family; } sil[] = {
        { "Mac13,1",  "MacBookPro" },
        { "Mac14,2",  "MacBookAir" },
        { "Mac14,3",  "MacBookPro" },
        { "Mac14,5",  "MacBookPro" },
        { "Mac14,7",  "MacBookAir" },
        { "Mac14,8",  "MacBookPro" },
        { "Mac14,9",  "MacBookAir" },
        { "Mac14,10", "MacBookAir" },
        { "Mac14,15", "MacBookAir" },
        { "Mac15,1",  "MacBookPro" },
        { "Mac15,2",  "MacBookAir" },
        { "Mac15,3",  "MacBookPro" },
        { "Mac15,4",  "MacBookAir" },
        { "Mac15,5",  "MacBookPro" },
        { "Mac15,6",  "MacBookPro" },
        { "Mac15,7",  "MacBookPro" },
        { "Mac15,8",  "iMac" },
        { "Mac15,9",  "iMac" },
        { "Mac15,10", "iMac" },
        { "Mac15,11", "MacBookPro" },
        { "Mac15,12", "MacBookPro" },
        { "Mac15,13", "MacBookPro" },
        { "Mac16,1",  "MacBookPro" },
        { "Mac16,2",  "MacBookPro" },
        { "Mac16,3",  "MacBookPro" },
        { "Mac16,4",  "MacBookPro" },
        { "Mac16,5",  "MacBookAir" },
        { "Mac16,6",  "MacBookAir" },
        { "Mac16,7",  "MacBookPro" },
        { "Mac16,8",  "MacBookPro" },
        { "Mac16,9",  "MacBookAir" },
        { "Mac16,10", "MacBookAir" },
    };
    const char *icns = NULL;
    NSImage *image = nil;
    guint i;

    if (sysctlbyname("hw.model", model, &len, NULL, 0) == 0)
    {
        const char *family = NULL;

        for (i = 0; i < G_N_ELEMENTS(fam); i++)
        {
            if (g_str_has_prefix(model, fam[i].prefix))
            {
                family = fam[i].prefix;
                break;
            }
        }
        if (family == NULL)
        {
            for (i = 0; i < G_N_ELEMENTS(sil); i++)
            {
                if (g_strcmp0(model, sil[i].id) == 0)
                {
                    family = sil[i].family;
                    break;
                }
            }
        }
        for (i = 0; family != NULL && i < G_N_ELEMENTS(fam); i++)
        {
            if (g_strcmp0(family, fam[i].prefix) == 0)
            {
                icns = pick_family_icns(fam[i].cands);
                break;
            }
        }
    }

    if (icns != NULL)
    {
        gchar *path = g_build_filename(
            "/System/Library/CoreServices/CoreTypes.bundle",
            "Contents", "Resources", icns, NULL);
        image = [[[NSImage alloc] initWithContentsOfFile:
                     [NSString stringWithUTF8String:path]] autorelease];
        g_free(path);
    }
    if (image == nil)
        image = [NSImage imageNamed:NSImageNameComputer];
    return pixbuf_from_nsimage(image, size);
}
