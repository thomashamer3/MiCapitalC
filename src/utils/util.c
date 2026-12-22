#include "util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0700)
#endif

static char g_error[512];

int fail(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_error, sizeof g_error, fmt, ap);
    va_end(ap);
    return -1;
}

const char *err_msg(void)
{
    return g_error;
}

void *list_grow(void *list, int n, size_t item_size)
{
    if (n > 0 && (n < 8 || (n & (n - 1)) != 0)) return list;
    list = realloc(list, (size_t)(n ? n * 2 : 8) * item_size);
    if (!list)
    {
        fputs("Sin memoria.\n", stderr);
        abort();
    }
    return list;
}

void str_copy(char *dst, size_t size, const char *src)
{
    size_t len = src ? strlen(src) : 0;
    if (len >= size)
    {
        len = size - 1;
        while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80) len--;
    }
    if (len) memcpy(dst, src, len);
    dst[len] = '\0';
}

void dir_make(const char *path)
{
    (void)make_dir(path);
}

void path_dir(const char *path, char *out, size_t size)
{
    size_t n = 0;
    for (size_t i = 0; path[i]; i++) if (path[i] == '/' || path[i] == '\\') n = i + 1;
    if (n >= size) n = 0;
    memcpy(out, path, n);
    out[n] = '\0';
}
