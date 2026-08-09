#include "core/parsers/common.h"

#include <string.h>

char *
lr_strip_inline_comment(const char *value, char **comment_out)
{
    const char *p;
    gboolean quoted = FALSE;
    char *result;
    char *comment = NULL;

    *comment_out = NULL;

    if (value == NULL)
    {
        return g_strdup("");
    }

    /* 整体被双引号包裹 */
    if (value[0] == '"')
    {
        const char *close = strchr(value + 1, '"');
        if (close != NULL)
        {
            /* 引号内的值 */
            result = g_strndup(value + 1, (gsize)(close - value - 1));
            /* 闭合引号之后的行内注释 */
            p = close + 1;
            while (*p == ' ' || *p == '\t')
                p++;
            if (*p == '#' || *p == ';')
            {
                comment = g_strstrip(g_strdup(p + 1));
            }
            *comment_out = comment;
            return result;
        }
        /* 引号未闭合，按普通文本处理 */
    }

    /* 普通文本：扫描未加引号的 ; 或 # 作为注释起点 */
    p = value;
    quoted = FALSE;
    while (*p != '\0')
    {
        if (*p == '"')
            quoted = !quoted;
        if (!quoted && (*p == ';' || *p == '#'))
        {
            comment = g_strstrip(g_strdup(p + 1));
            break;
        }
        p++;
    }

    result = (comment != NULL)
                 ? g_strndup(value, (gsize)(p - value))
                 : g_strdup(value);
    result = g_strstrip(result);
    *comment_out = comment;
    return result;
}

gboolean
lr_split_key_value(const char *line, const char *delims,
                   char **key_out, char **value_out, gsize *value_off)
{
    const char *p;
    const char *v;
    gboolean in_quotes = FALSE;

    *key_out = NULL;
    *value_out = NULL;
    if (value_off != NULL)
        *value_off = 0;

    if (line == NULL)
        return FALSE;

    p = line;
    while (*p != '\0')
    {
        if (*p == '"')
            in_quotes = !in_quotes;
        if (!in_quotes && strchr(delims, *p) != NULL)
            break;
        p++;
    }

    if (*p == '\0')
        return FALSE; /* 未找到分隔符 */

    /* 跳过值前的空白，定位值起点 */
    v = p + 1;
    while (*v == ' ' || *v == '\t')
        v++;

    *key_out = g_strstrip(g_strndup(line, (gsize)(p - line)));
    *value_out = g_strstrip(g_strdup(v));
    if (value_off != NULL)
        *value_off = (gsize)(v - line);

    if (**key_out == '\0')
    {
        g_free(*key_out);
        g_free(*value_out);
        *key_out = NULL;
        *value_out = NULL;
        return FALSE;
    }

    return TRUE;
}

/* 判断注释行并更新「上方最近的一条」说明文字（# / ; / // 前缀） */
gboolean
lr_capture_comment(const char *line, char **pending)
{
    const char *p;

    if (line[0] == '#')
    {
        p = line;
        while (*p == '#')
            p++;
    }
    else if (line[0] == ';')
    {
        p = line;
        while (*p == ';')
            p++;
    }
    else if (line[0] == '/' && line[1] == '/')
    {
        p = line + 2;
    }
    else
    {
        return FALSE;
    }

    g_free(*pending);
    *pending = g_strstrip(g_strdup(p));
    return TRUE;
}

gboolean
lr_parse_section_kv(const char *content, gsize length, LrConfigFile *file)
{
    gchar **lines = NULL;
    gchar **linep;
    char *section = NULL;
    char *pending_comment = NULL;
    guint line_index = 0;

    (void)length;
    if (content == NULL)
    {
        file->parsed = FALSE;
        return FALSE;
    }

    lines = g_strsplit(content, "\n", -1);

    for (linep = lines; linep != NULL && *linep != NULL; linep++, line_index++)
    {
        gchar *raw_orig; /* 原始行（含首尾空白），用于写回 */
        gsize lead = 0;
        char *line;

        raw_orig = g_strdup(*linep);
        while ((*linep)[lead] == ' ' || (*linep)[lead] == '\t')
            lead++;
        line = g_strstrip(*linep);

        if (*line == '\0')
        {
            g_free(raw_orig);
            continue;
        }

        /* 注释行 */
        if (lr_capture_comment(line, &pending_comment))
        {
            g_free(raw_orig);
            continue;
        }

        /* 节 */
        if (line[0] == '[')
        {
            char *close = strchr(line, ']');
            if (close != NULL)
            {
                g_free(section);
                section = g_strndup(line + 1, (gsize)(close - line - 1));
            }
            g_free(raw_orig);
            continue;
        }

        /* 键值对 */
        {
            char *key = NULL, *raw_value = NULL;
            gsize value_off = 0;
            if (!lr_split_key_value(line, "=:", &key, &raw_value, &value_off))
            {
                g_free(raw_orig);
                continue;
            }

            char *inline_comment = NULL;
            char *value = lr_strip_inline_comment(raw_value, &inline_comment);

            LrConfigItem *item = lr_config_item_new(
                key, value, lr_value_detect_type(value), section,
                pending_comment != NULL ? pending_comment : inline_comment);
            if (pending_comment != NULL && inline_comment != NULL)
            {
                char *merged = g_strconcat(pending_comment, "\n",
                                           inline_comment, NULL);
                g_free(item->comment);
                item->comment = merged;
            }

            /* 写回定位信息（偏移换算到含行首空白的原始行） */
            item->raw_line = raw_orig;
            item->line_index = line_index;
            item->value_off = lead + value_off;
            item->raw_value = g_strdup(raw_value);

            g_ptr_array_add(file->items, item);
            file->parsed = TRUE;

            g_free(key);
            g_free(raw_value);
            g_free(value);
            g_free(inline_comment);
        }
    }

    g_strfreev(lines);
    g_free(section);
    g_free(pending_comment);
    return file->parsed;
}
