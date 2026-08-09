#include "ui/menubar.h"

#import <AppKit/AppKit.h>

static LrMainWindow *g_mw;

/* 菜单动作目标：把 NSMenuItem 动作转发到主窗口的 C 动作桥 */
@interface LRMenuTarget : NSObject
@end

@implementation LRMenuTarget
- (void)doExport:(id)sender
{
    (void)sender;
    lr_main_window_export_activate(g_mw);
}
- (void)doSave:(id)sender
{
    (void)sender;
    lr_main_window_save_activate(g_mw);
}
- (void)doCopyName:(id)sender
{
    (void)sender;
    lr_main_window_copy_name_activate(g_mw);
}
- (void)doRefresh:(id)sender
{
    (void)sender;
    lr_main_window_refresh_activate(g_mw);
}
- (void)doAbout:(id)sender
{
    (void)sender;
    lr_main_window_about_activate(g_mw);
}
- (void)doQuit:(id)sender
{
    (void)sender;
    lr_main_window_quit_activate(g_mw);
}
- (void)doAddFav:(id)sender
{
    (void)sender;
    lr_main_window_add_favorite(g_mw);
}
- (void)doRemoveFav:(id)sender
{
    (void)sender;
    lr_main_window_remove_favorite(g_mw);
}
- (void)doOpenFav:(id)sender
{
    lr_main_window_open_favorite(g_mw, [[sender title] UTF8String]);
}
@end

static LRMenuTarget *g_target;

/* 收藏夹子菜单：每次显示前重建（与应用内「显示时刷新」行为一致） */
@interface LRFavoritesDelegate : NSObject <NSMenuDelegate>
@end

@implementation LRFavoritesDelegate
- (void)menuNeedsUpdate:(NSMenu *)menu
{
    GList *list;
    GList *l;

    [menu removeAllItems];

    NSMenuItem *add = [[NSMenuItem alloc] initWithTitle:@"添加到收藏夹…"
                                                 action:@selector(doAddFav:)
                                          keyEquivalent:@""];
    [add setTarget:g_target];
    [menu addItem:add];

    NSMenuItem *rm = [[NSMenuItem alloc] initWithTitle:@"删除收藏夹…"
                                                action:@selector(doRemoveFav:)
                                         keyEquivalent:@""];
    [rm setTarget:g_target];
    [menu addItem:rm];
    [menu addItem:[NSMenuItem separatorItem]];

    list = lr_main_window_favorites_list();
    for (l = list; l != NULL; l = l->next)
    {
        const char *name = l->data;
        NSMenuItem *item =
            [[NSMenuItem alloc] initWithTitle:[NSString stringWithUTF8String:name]
                                       action:@selector(doOpenFav:)
                                keyEquivalent:@""];
        [item setTarget:g_target];
        [menu addItem:item];
    }
    g_list_free_full(list, g_free);
}
@end

/* 添加一个动作菜单项（无快捷键，避免与 GTK 窗口内快捷键重复触发） */
static void
add_action_item(NSMenu *menu, NSString *title, SEL action)
{
    NSMenuItem *item =
        [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:@""];
    [item setTarget:g_target];
    [menu addItem:item];
}

void
lr_menubar_install(LrMainWindow *mw)
{
    static gboolean inited = FALSE;
    NSMenu *main_menu, *sub, *fav_menu;
    NSMenuItem *root, *item;
    LRFavoritesDelegate *fav_delegate;

    if (inited)
        return;
    inited = TRUE;
    g_mw = mw;
    g_target = [LRMenuTarget new];
    fav_delegate = [LRFavoritesDelegate new];

    main_menu = [[NSMenu alloc] init];

    /* 应用菜单（最左） */
    root = [[NSMenuItem alloc] init];
    [root setTitle:@"macos-regedit"];
    [main_menu addItem:root];
    sub = [[NSMenu alloc] init];
    item = [[NSMenuItem alloc] initWithTitle:@"关于注册表编辑器"
                                      action:@selector(doAbout:)
                               keyEquivalent:@""];
    [item setTarget:g_target];
    [sub addItem:item];
    [sub addItem:[NSMenuItem separatorItem]];
    item = [[NSMenuItem alloc] initWithTitle:@"退出 macos-regedit"
                                      action:@selector(doQuit:)
                               keyEquivalent:@"q"];
    [item setTarget:g_target];
    [sub addItem:item];
    [root setSubmenu:sub];

    /* 文件 */
    root = [NSMenuItem new];
    [main_menu addItem:root];
    sub = [[NSMenu alloc] initWithTitle:@"文件"];
    add_action_item(sub, @"导出…", @selector(doExport:));
    [root setSubmenu:sub];

    /* 编辑 */
    root = [NSMenuItem new];
    [main_menu addItem:root];
    sub = [[NSMenu alloc] initWithTitle:@"编辑"];
    add_action_item(sub, @"复制项名称", @selector(doCopyName:));
    add_action_item(sub, @"保存修改", @selector(doSave:));
    [root setSubmenu:sub];

    /* 查看 */
    root = [NSMenuItem new];
    [main_menu addItem:root];
    sub = [[NSMenu alloc] initWithTitle:@"查看"];
    add_action_item(sub, @"刷新", @selector(doRefresh:));
    [root setSubmenu:sub];

    /* 收藏夹（动态重建） */
    root = [NSMenuItem new];
    [main_menu addItem:root];
    fav_menu = [[NSMenu alloc] initWithTitle:@"收藏夹"];
    [fav_menu setDelegate:fav_delegate];
    [root setSubmenu:fav_menu];

    /* 帮助 */
    root = [NSMenuItem new];
    [main_menu addItem:root];
    sub = [[NSMenu alloc] initWithTitle:@"帮助"];
    add_action_item(sub, @"关于注册表编辑器", @selector(doAbout:));
    [root setSubmenu:sub];

    NSApp.mainMenu = main_menu;
}
