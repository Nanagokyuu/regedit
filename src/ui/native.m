#include "ui/native.h"

#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <gio/gio.h>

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

GdkPixbuf *
lr_native_computer_icon(gint size)
{
    NSImage *image = [NSImage imageNamed:NSImageNameComputer];
    return pixbuf_from_nsimage(image, size);
}

GdkPixbuf *
lr_native_imac_icon(gint size)
{
    /* iMac 图标：用于「计算机」根节点，更贴近 Windows「此电脑」的形态。
     * 新版 SDK 已移除 NSImageNameIMac 常量，按文档约定用字符串名
     * （常量名去掉 ImageName 前缀）运行时解析，失败回退通用电脑图标 */
    NSImage *image = [NSImage imageNamed:@"NSiMac"];
    if (image == nil)
        image = [NSImage imageNamed:NSImageNameComputer];
    return pixbuf_from_nsimage(image, size);
}
