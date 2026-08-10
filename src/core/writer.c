#include "core/writer.h"
#include "core/roots.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* 每个文件最多保留的备份份数（数字轮转：.bak 最新 → .bak.N-1 最旧） */
#define LR_MAX_BACKUPS 3

/* ---------- 单行重建 ---------- */

/* 从 raw_value 中分离「值本体 + 行内注释后缀」（保留注释原文及其前导空白）。
 * 值本体用 new_data 替换；原值若为双引号包裹则保持引号。返回新分配文本。 */
static char *
rebuild_value_text(const char *raw_value, const char *new_data)
{
    const char *p;
    gboolean in_quotes = FALSE;
    gboolean quoted = (raw_value[0] == '"');
    const char *suffix = raw_value + strlen(raw_value);

    for (p = raw_value; *p != '\0'; p++)
    {
        if (*p == '"')
            in_quotes = !in_quotes;
        if (!in_quotes && (*p == '#' || *p == ';') && p > raw_value)
        {
            const char *c = p;
            while (c > raw_value && (c[-1] == ' ' || c[-1] == '\t'))
                c--;
            suffix = c;
            break;
        }
    }

    char *body = quoted ? g_strdup_printf("\"%s\"", new_data)
                        : g_strdup(new_data);
    char *out = g_strconcat(body, suffix, NULL);
    g_free(body);
    return out;
}

/* 注释标记长度（#… / ;… / //；跳过行首空白后检测），无标记返回 0。
 * *lead 输出行首空白数（可为 NULL）。 */
static gsize
comment_prefix_len(const char *s, gsize *lead_out)
{
    gsize lead = 0;
    gsize n = 0;

    while (s[lead] == ' ' || s[lead] == '\t')
        lead++;
    if (lead_out != NULL)
        *lead_out = lead;
    s += lead;

    if (s[0] == '#')
    {
        while (s[n] == '#' || s[n] == ';')
            n++;
        return n;
    }
    if (s[0] == ';')
    {
        while (s[n] == ';')
            n++;
        return n;
    }
    if (s[0] == '/' && s[1] == '/')
        return 2;
    return 0;
}

/* 按 item 的编辑状态重建其所在行 */
static char *
rebuild_line(LrConfigItem *item)
{
    const gchar *rl = item->raw_line;
    gsize lead = 0;
    gsize prefix = comment_prefix_len(rl, &lead);
    gboolean was_enabled = (prefix == 0);
    gboolean now_enabled = item->enabled;
    gsize voff = item->value_off;
    gsize vlen = strlen(item->raw_value);
    char *line;
    char *new_value;
    gsize line_len;
    GString *out;

    if (now_enabled && !was_enabled)
    {
        /* 启用：只剥掉注释标记、保留行首缩进，值偏移随之左移 */
        GString *l = g_string_new(NULL);
        g_string_append_len(l, rl, lead);
        g_string_append(l, rl + lead + prefix);
        line = g_string_free(l, FALSE);
        voff = voff >= prefix ? voff - prefix : 0;
    }
    else if (!now_enabled && was_enabled)
    {
        /* 禁用：行首加 # */
        line = g_strconcat("#", rl, NULL);
        voff += 1;
    }
    else
    {
        line = g_strdup(rl);
    }

    line_len = strlen(line);
    if (voff + vlen > line_len)
        vlen = line_len - voff; /* 防御：值区间越界则截断 */

    new_value = rebuild_value_text(item->raw_value, item->data);
    out = g_string_new(NULL);
    g_string_append_len(out, line, voff);
    g_string_append(out, new_value);
    g_string_append_len(out, line + voff + vlen, line_len - voff - vlen);

    g_free(line);
    g_free(new_value);
    return g_string_free(out, FALSE);
}

gchar *
lr_render_items_text(const char *content, GPtrArray *items, guint *skipped)
{
    gchar **lines;
    gchar **lp;
    guint cur = 0;
    guint n = 0;
    guint i;
    gchar *out;

    if (content == NULL || items == NULL || items->len == 0)
        return NULL;

    lines = g_strsplit(content, "\n", -1);
    lp = lines;

    for (i = 0; i < items->len; i++)
    {
        LrConfigItem *item = g_ptr_array_index(items, i);

        if (item->raw_line == NULL)
        {
            n++; /* 新建/树形项：无法定位行，跳过 */
            continue;
        }
        while (cur < item->line_index && *lp != NULL)
        {
            lp++;
            cur++;
        }
        if (*lp == NULL)
        {
            n++; /* 行号越界（异常数据），跳过 */
            continue;
        }
        g_free(*lp);
        *lp = rebuild_line(item);
        lp++;
        cur++;
    }

    if (skipped != NULL)
        *skipped = n;

    /* g_strsplit/g_strjoinv 对换行无损：文件末尾的 \n 会保留为
     * 空尾元素，join 后原样还原，无需额外追加 */
    out = g_strjoinv("\n", lines);
    g_strfreev(lines);
    return out;
}

/* ---------- 写盘 ---------- */

gboolean
lr_path_allows_admin_write(const char *path)
{
    GStatBuf st;
    gchar *real;
    gchar *user_root;
    const char *cand[3];
    gboolean ok = FALSE;
    gint i;

    if (path == NULL || *path == '\0' || strchr(path, '\n') != NULL)
        return FALSE;
    if (g_lstat(path, &st) != 0 || S_ISLNK(st.st_mode))
        return FALSE;
    if (!g_file_test(path, G_FILE_TEST_IS_REGULAR))
        return FALSE;

    real = realpath(path, NULL);
    if (real == NULL)
        return FALSE;

    /* 必须位于三个配置根目录内 */
    user_root = lr_root_user();
    cand[0] = lr_root_system();
    cand[1] = lr_root_boot();
    cand[2] = user_root;

    for (i = 0; i < 3; i++)
    {
        gchar *rreal = realpath(cand[i], NULL);
        gsize rl;

        if (rreal == NULL)
            continue;
        rl = strlen(rreal);
        if (strncmp(real, rreal, rl) == 0 &&
            (real[rl] == '\0' || real[rl] == '/'))
        {
            ok = TRUE;
            g_free(rreal);
            break;
        }
        g_free(rreal);
    }

    g_free(real);
    g_free(user_root);
    return ok;
}

gchar *
lr_backup_path(const char *path)
{
    const char *base = g_get_user_config_dir();
    gchar *root;
    const char *rel = path;
    gchar *out;

    if (base == NULL)
        base = g_get_home_dir();
    root = g_build_filename(base, "macos-regedit", "backups", NULL);
    while (*rel == '/')
        rel++;
    out = g_build_filename(root, rel, NULL);
    g_free(root);
    {
        gchar *with_ext = g_strconcat(out, ".bak", NULL);
        g_free(out);
        out = with_ext;
    }
    return out;
}

/* 保存新备份前轮转旧备份：.bak.N-2 → .bak.N-1 … .bak → .bak.1，
 * 超出 LR_MAX_BACKUPS 份的最旧一份被覆盖淘汰；源不存在时忽略错误 */
static void
rotate_backups(const char *bak)
{
    gint i;

    for (i = LR_MAX_BACKUPS - 1; i >= 1; i--)
    {
        gchar *from = (i == 1) ? g_strdup(bak)
                               : g_strdup_printf("%s.%d", bak, i - 1);
        gchar *to = g_strdup_printf("%s.%d", bak, i);

        g_rename(from, to);
        g_free(from);
        g_free(to);
    }
}

/* 经 osascript 管理员授权写入：内容先落临时文件，授权命令仅做原位覆盖 */
static gboolean
write_as_admin(const char *path, const char *content, GError **err)
{
    GError *e = NULL;
    gchar *tmp;
    gint fd;
    gchar *qpath, *qtmp, *sh, *script;
    GSubprocess *proc;
    gboolean ok = FALSE;

    if (!lr_path_allows_admin_write(path))
    {
        g_set_error_literal(err, G_FILE_ERROR, G_FILE_ERROR_ACCES,
                            "该路径不在允许的配置目录内，已拒绝以管理员权限写入。");
        return FALSE;
    }

    tmp = g_strdup_printf("%s/macos-regedit-XXXXXX", g_get_tmp_dir());
    fd = g_mkstemp(tmp);
    if (fd < 0)
    {
        g_set_error_literal(err, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                            "无法创建临时文件。");
        g_free(tmp);
        return FALSE;
    }
    close(fd);

    if (!g_file_set_contents(tmp, content, -1, &e))
    {
        g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_FAILED, "写入临时文件失败：%s",
                    e->message);
        g_clear_error(&e);
        g_unlink(tmp);
        g_free(tmp);
        return FALSE;
    }

    /* 原位覆盖（cat 重定向保留文件属主与权限）；备份已在写盘前
     * 由 lr_write_config_file 统一写入用户目录 */
    qpath = g_shell_quote(path);
    qtmp = g_shell_quote(tmp);
    sh = g_strdup_printf("cat < %s > %s", qtmp, qpath);
    /* g_shell_quote 只用单引号，嵌入 AppleScript 双引号字符串是安全的 */
    script = g_strdup_printf("do shell script \"%s\" with administrator privileges",
                             sh);
    g_free(sh);
    g_free(qtmp);
    g_free(qpath);

    proc = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
                                G_SUBPROCESS_FLAGS_STDERR_SILENCE,
                            &e, "osascript", "-e", script, NULL);
    g_free(script);

    if (proc == NULL)
    {
        g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                    "无法启动授权进程：%s", e->message);
        g_clear_error(&e);
    }
    else if (g_subprocess_wait_check(proc, NULL, &e))
    {
        ok = TRUE;
    }
    else
    {
        g_set_error(err, G_FILE_ERROR, G_FILE_ERROR_FAILED,
                    "管理员授权失败：%s", e->message);
        g_clear_error(&e);
    }

    g_object_unref(proc);
    g_unlink(tmp);
    g_free(tmp);
    return ok;
}

gboolean
lr_write_config_file(const char *path, const char *content, GError **err)
{
    GStatBuf st;
    GError *e = NULL;
    gboolean ok;

    if (path == NULL || content == NULL || g_lstat(path, &st) != 0 ||
        !S_ISREG(st.st_mode))
    {
        g_set_error_literal(err, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                            "目标不是可写回的普通文件。");
        return FALSE;
    }

    /* 备份到统一目录（用户目录，无需提权；原文件不可读则跳过） */
    {
        gchar *old = NULL;
        gsize old_len = 0;
        GError *be = NULL;

        if (g_file_get_contents(path, &old, &old_len, &be))
        {
            gchar *bak = lr_backup_path(path);
            gchar *bak_dir = g_path_get_dirname(bak);
            g_mkdir_with_parents(bak_dir, 0700);
            rotate_backups(bak);
            g_file_set_contents(bak, old, (gssize)old_len, &be);
            g_clear_error(&be);
            g_free(bak_dir);
            g_free(bak);
            g_free(old);
        }
        g_clear_error(&be);
    }

    ok = g_file_set_contents(path, content, -1, &e);
    if (ok)
        return TRUE;

    /* 权限类错误走 sudo 提权；其余错误直接上报 */
    if (e->code != G_FILE_ERROR_PERM && e->code != G_FILE_ERROR_ACCES &&
        e->code != G_FILE_ERROR_ROFS)
    {
        g_propagate_error(err, e);
        return FALSE;
    }
    g_clear_error(&e);

    return write_as_admin(path, content, err);
}
