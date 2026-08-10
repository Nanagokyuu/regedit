#include "test_runner.h"
#include "core/writer.h"
#include "core/format.h"

#include <glib/gstdio.h>

/* 解析内存内容并返回 file（调用者释放） */
static LrConfigFile *
parse_content(const char *content)
{
    gchar *path = g_build_filename(g_get_tmp_dir(), "lr-writer-test.cfg", NULL);
    LrConfigFile *file = lr_parse_config_content(path, content, strlen(content));
    g_free(path);
    return file;
}

/* 渲染并断言结果：把第一个可写回项的值改为 new_data 后渲染 */
static void
check_render(const char *content, const char *new_data, const char *expect,
             guint expect_skipped)
{
    LrConfigFile *file = parse_content(content);
    guint skipped = 999;
    gchar *out;

    TEST_ASSERT(file != NULL);
    TEST_ASSERT(file->parsed);
    TEST_ASSERT(file->items->len > 0);

    /* 找到第一个可写回项，模拟编辑 */
    LrConfigItem *item = NULL;
    guint i;
    for (i = 0; i < file->items->len; i++)
    {
        LrConfigItem *it = g_ptr_array_index(file->items, i);
        if (it->raw_line != NULL)
        {
            item = it;
            break;
        }
    }
    TEST_ASSERT(item != NULL);
    if (item == NULL)
    {
        lr_config_file_free(file);
        return;
    }

    g_free(item->data);
    item->data = g_strdup(new_data);

    out = lr_render_items_text(content, file->items, &skipped);
    TEST_ASSERT(out != NULL);
    TEST_ASSERT_STR_EQ(out, expect);
    TEST_ASSERT(skipped == expect_skipped);
    g_free(out);
    lr_config_file_free(file);
}

/* 渲染并断言：把内容中指定 key 的项改为 new_data 后渲染（keyword 格式需要
 * 至少一条非注释行才会被嗅探识别，故内容需含锚点行）。 */
static void
check_render_key(const char *content, const char *key, const char *new_data,
                 const char *expect)
{
    LrConfigFile *file = parse_content(content);
    LrConfigItem *item = NULL;
    guint skipped = 999;
    gchar *out;
    guint i;

    TEST_ASSERT(file != NULL && file->parsed);
    for (i = 0; i < file->items->len; i++)
    {
        LrConfigItem *it = g_ptr_array_index(file->items, i);
        if (g_strcmp0(it->key, key) == 0)
        {
            item = it;
            break;
        }
    }
    TEST_ASSERT(item != NULL);
    if (item == NULL)
    {
        lr_config_file_free(file);
        return;
    }

    g_free(item->data);
    item->data = g_strdup(new_data);

    out = lr_render_items_text(content, file->items, &skipped);
    TEST_ASSERT_STR_EQ(out, expect);
    TEST_ASSERT(skipped == 0);
    g_free(out);
    lr_config_file_free(file);
}

void test_writer(void)
{
    /* 1. INI：修改值，保留缩进/引号/行内注释 */
    check_render(
        "[main]\n"
        "  key = \"hello world\" # 说明\n",
        "bye",
        "[main]\n"
        "  key = \"bye\" # 说明\n",
        0);

    /* 2. 扁平 KV：修改值（kv 分隔符含空白，值内不出现 = 时无歧义） */
    check_render("FOO=bar\n", "baz", "FOO=baz\n", 0);

    /* 3. keyword：禁用项启用（去掉 #） */
    {
        const char *content = "#Port 22\nHostKeyAlgorithms ssh-ed25519\n";
        LrConfigFile *file = parse_content(content);
        LrConfigItem *port = g_ptr_array_index(file->items, 0);
        guint skipped = 999;
        gchar *out;

        TEST_ASSERT(file->items->len == 2);
        TEST_ASSERT(!port->enabled);
        port->enabled = TRUE;
        out = lr_render_items_text(content, file->items, &skipped);
        TEST_ASSERT_STR_EQ(out, "Port 22\nHostKeyAlgorithms ssh-ed25519\n");
        TEST_ASSERT(skipped == 0);
        g_free(out);
        lr_config_file_free(file);
    }

    /* 4. keyword：启用项禁用（行首加 #） */
    {
        const char *content = "Port 22\n";
        LrConfigFile *file = parse_content(content);
        LrConfigItem *port = g_ptr_array_index(file->items, 0);
        gchar *out;

        port->enabled = FALSE;
        out = lr_render_items_text(content, file->items, NULL);
        TEST_ASSERT_STR_EQ(out, "#Port 22\n");
        g_free(out);
        lr_config_file_free(file);
    }

    /* 5. 无可写回项（如树形项）时全部跳过并计数 */
    {
        LrConfigFile *file = lr_config_file_new("/tmp/none");
        guint skipped = 0;
        gchar *out;

        /* 手工构造一个 raw_line == NULL 的项 */
        LrConfigItem *item = lr_config_item_new("x", "1", LR_VALUE_NUMBER,
                                                NULL, NULL);
        g_ptr_array_add(file->items, item);
        file->parsed = TRUE;

        out = lr_render_items_text("x = 1\n", file->items, &skipped);
        TEST_ASSERT(out != NULL);
        TEST_ASSERT_STR_EQ(out, "x = 1\n"); /* 内容未变 */
        TEST_ASSERT(skipped == 1);
        g_free(out);
        lr_config_file_free(file);
    }

    /* 5.1 回归（ssh_config 事故）：注释行 # 后有空白，改值不得伤及关键字 */
    check_render_key("Include anchor\n#   ForwardAgent no\n", "ForwardAgent",
                     "NEW", "Include anchor\n#   ForwardAgent NEW\n");
    check_render_key("Include anchor\n#   PasswordAuthentication yes\n",
                     "PasswordAuthentication", "no",
                     "Include anchor\n#   PasswordAuthentication no\n");
    check_render_key("Include anchor\n#   IdentityFile ~/.ssh/id_rsa\n",
                     "IdentityFile", "~/.ssh/id_other",
                     "Include anchor\n#   IdentityFile ~/.ssh/id_other\n");
    check_render_key("Include anchor\n# Host *\n", "Host", "foo",
                     "Include anchor\n# Host foo\n");

    /* 5.2 回归：带缩进的注释行改值（\t# Key value） */
    check_render_key("Include anchor\n\t# GSSAPIAuthentication yes\n",
                     "GSSAPIAuthentication", "no",
                     "Include anchor\n\t# GSSAPIAuthentication no\n");

    /* 5.3 回归：启用 #   Port 22（# 后有空白）→ 去 # 保留缩进、值正确 */
    {
        const char *content = "Include anchor\n#   Port 22\n";
        LrConfigFile *file = parse_content(content);
        LrConfigItem *port = NULL;
        gchar *out;
        guint i;

        for (i = 0; i < file->items->len; i++)
        {
            LrConfigItem *it = g_ptr_array_index(file->items, i);
            if (g_strcmp0(it->key, "Port") == 0)
            {
                port = it;
                break;
            }
        }
        TEST_ASSERT(port != NULL);
        TEST_ASSERT(!port->enabled);
        port->enabled = TRUE;
        out = lr_render_items_text(content, file->items, NULL);
        TEST_ASSERT_STR_EQ(out, "Include anchor\n   Port 22\n");
        g_free(out);
        lr_config_file_free(file);
    }

    /* 5.4 回归：启用 + 改值 */
    {
        const char *content = "Include anchor\n#   Port 22\n";
        LrConfigFile *file = parse_content(content);
        LrConfigItem *port = NULL;
        gchar *out;
        guint i;

        for (i = 0; i < file->items->len; i++)
        {
            LrConfigItem *it = g_ptr_array_index(file->items, i);
            if (g_strcmp0(it->key, "Port") == 0)
            {
                port = it;
                break;
            }
        }
        TEST_ASSERT(port != NULL);
        port->enabled = TRUE;
        g_free(port->data);
        port->data = g_strdup("2222");
        out = lr_render_items_text(content, file->items, NULL);
        TEST_ASSERT_STR_EQ(out, "Include anchor\n   Port 2222\n");
        g_free(out);
        lr_config_file_free(file);
    }

    /* 5.5 回归：带缩进的注释行启用（只剥标记、保留缩进） */
    {
        const char *content = "Include anchor\n\t# GSSAPIAuthentication yes\n";
        LrConfigFile *file = parse_content(content);
        LrConfigItem *item = NULL;
        gchar *out;
        guint i;

        for (i = 0; i < file->items->len; i++)
        {
            LrConfigItem *it = g_ptr_array_index(file->items, i);
            if (g_strcmp0(it->key, "GSSAPIAuthentication") == 0)
            {
                item = it;
                break;
            }
        }
        TEST_ASSERT(item != NULL);
        item->enabled = TRUE;
        out = lr_render_items_text(content, file->items, NULL);
        TEST_ASSERT_STR_EQ(out, "Include anchor\n\t GSSAPIAuthentication yes\n");
        g_free(out);
        lr_config_file_free(file);
    }

    /* 5.6 回归（本次事故最小复现）：真实 ssh_config 片段，无编辑渲染必须
     * 逐字节还原 —— 原实现对被注释的单 token 行会造成关键字损坏 */
    {
        const char *content =
            "Include /etc/ssh/ssh_config.d/*\n"
            "\n"
            "# Host *\n"
            "#   ForwardAgent no\n"
            "#   ForwardX11 no\n"
            "#   PasswordAuthentication yes\n"
            "#   HostbasedAuthentication no\n"
            "#   GSSAPIAuthentication no\n"
            "#   GSSAPIDelegateCredentials no\n"
            "#   BatchMode no\n"
            "#   CheckHostIP no\n"
            "#   AddressFamily any\n"
            "#   ConnectTimeout 0\n"
            "#   StrictHostKeyChecking ask\n"
            "#   IdentityFile ~/.ssh/id_rsa\n"
            "#   IdentityFile ~/.ssh/id_dsa\n"
            "#   IdentityFile ~/.ssh/id_ecdsa\n"
            "#   IdentityFile ~/.ssh/id_ed25519\n"
            "#   Port 22\n"
            "#   Ciphers aes128-ctr,aes192-ctr,aes256-ctr,aes128-cbc,3des-cbc\n"
            "#   MACs hmac-md5,hmac-sha1,umac-64@openssh.com\n"
            "#   EscapeChar ~\n"
            "#   Tunnel no\n"
            "#   TunnelDevice any:any\n"
            "#   PermitLocalCommand no\n"
            "#   VisualHostKey no\n"
            "#   ProxyCommand ssh -q -W %h:%p gateway.example.com\n"
            "#   RekeyLimit 1G 1h\n"
            "#   UserKnownHostsFile ~/.ssh/known_hosts.d/%k\n";
        LrConfigFile *file = parse_content(content);
        guint skipped = 999;
        gchar *out;

        TEST_ASSERT(file->parsed);
        TEST_ASSERT(file->items->len > 0);
        out = lr_render_items_text(content, file->items, &skipped);
        TEST_ASSERT(out != NULL);
        TEST_ASSERT_STR_EQ(out, content);
        TEST_ASSERT(skipped == 0);
        g_free(out);
        lr_config_file_free(file);
    }

    /* 6. 写盘：直接写 + 备份 */
    {
        gchar *dir = g_build_filename(g_get_tmp_dir(), "lr-writer-disk-test", NULL);
        gchar *path = g_build_filename(dir, "sample.cfg", NULL);
        GError *err = NULL;
        gchar *read_back = NULL;

        g_mkdir_with_parents(dir, 0700);
        TEST_ASSERT(g_file_set_contents(path, "A = 1\n", -1, &err));
        g_clear_error(&err);

        TEST_ASSERT(lr_write_config_file(path, "A = 2\n", &err));
        g_clear_error(&err);

        TEST_ASSERT(g_file_get_contents(path, &read_back, NULL, &err));
        g_clear_error(&err);
        TEST_ASSERT_STR_EQ(read_back, "A = 2\n");
        g_free(read_back);

        /* 备份在统一备份目录且为旧内容；原文件旁不再生成 .bak */
        {
            gchar *bak = lr_backup_path(path);
            gchar *old = NULL;
            gchar *side_bak = g_strdup_printf("%s.bak", path);

            TEST_ASSERT(g_file_get_contents(bak, &old, NULL, &err));
            g_clear_error(&err);
            TEST_ASSERT_STR_EQ(old, "A = 1\n");
            g_free(old);
            TEST_ASSERT(!g_file_test(side_bak, G_FILE_TEST_EXISTS));
            g_free(side_bak);
            g_free(bak);
        }

        /* 轮转：再连续保存 3 次后，保留最近 3 份、最旧淘汰 */
        {
            gchar *bak = lr_backup_path(path);
            gchar *b1 = g_strdup_printf("%s.1", bak);
            gchar *b2 = g_strdup_printf("%s.2", bak);
            gchar *b3 = g_strdup_printf("%s.3", bak);
            gchar *buf = NULL;

            TEST_ASSERT(lr_write_config_file(path, "A = 3\n", &err));
            g_clear_error(&err);
            TEST_ASSERT(lr_write_config_file(path, "A = 4\n", &err));
            g_clear_error(&err);
            TEST_ASSERT(lr_write_config_file(path, "A = 5\n", &err));
            g_clear_error(&err);

            TEST_ASSERT(g_file_get_contents(bak, &buf, NULL, &err));
            g_clear_error(&err);
            TEST_ASSERT_STR_EQ(buf, "A = 4\n");
            g_free(buf);

            TEST_ASSERT(g_file_get_contents(b1, &buf, NULL, &err));
            g_clear_error(&err);
            TEST_ASSERT_STR_EQ(buf, "A = 3\n");
            g_free(buf);

            TEST_ASSERT(g_file_get_contents(b2, &buf, NULL, &err));
            g_clear_error(&err);
            TEST_ASSERT_STR_EQ(buf, "A = 2\n");
            g_free(buf);

            /* 最多 3 份：第 4 份不存在 */
            TEST_ASSERT(!g_file_test(b3, G_FILE_TEST_EXISTS));

            g_free(b3);
            g_free(b2);
            g_free(b1);
            g_free(bak);
        }

        /* 清理（含统一备份目录中的文件） */
        {
            gchar *bak = lr_backup_path(path);
            gchar *bak_dir = g_path_get_dirname(bak);
            gchar *b1 = g_strdup_printf("%s.1", bak);
            gchar *b2 = g_strdup_printf("%s.2", bak);
            g_unlink(b2);
            g_unlink(b1);
            g_unlink(bak);
            g_free(b2);
            g_free(b1);
            g_rmdir(bak_dir);
            g_free(bak_dir);
            g_free(bak);
            g_unlink(path);
            g_rmdir(dir);
        }
        g_free(dir);
        g_free(path);
    }

    /* 7. 管理员写路径白名单 */
    {
        TEST_ASSERT(!lr_path_allows_admin_write(NULL));
        TEST_ASSERT(!lr_path_allows_admin_write("/tmp/whatever"));
        TEST_ASSERT(!lr_path_allows_admin_write("/etc"));
        {
            gchar *tmp = g_build_filename(g_get_tmp_dir(), "lr-admin-test", NULL);
            GError *err = NULL;
            g_file_set_contents(tmp, "x\n", -1, &err);
            g_clear_error(&err);
            TEST_ASSERT(!lr_path_allows_admin_write(tmp));
            g_unlink(tmp);
            g_free(tmp);
        }
        /* 位于 /etc 内的普通文件允许 */
        {
            gchar *real = realpath("/etc/hosts", NULL);
            if (real != NULL)
            {
                TEST_ASSERT(lr_path_allows_admin_write("/etc/hosts"));
                g_free(real);
            }
        }
    }
}
