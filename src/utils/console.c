#include "console.h"
#include "money.h"
#include "util.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

static int g_color, g_eof;

void con_init(void)
{
    int tty = isatty(fileno(stdout));
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (tty) tty = GetConsoleMode(h, &mode) && SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
    g_color = tty && !getenv("NO_COLOR");
}

const char *con_color(const char *code)
{
    return g_color ? code : "";
}

void con_title(const char *title)
{
    printf("\n%s%s══ %s ══%s\n", C_BOLD, C_CYAN, title, C_RESET);
}

void con_ok(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("%s✔ ", C_GREEN);
    vprintf(fmt, ap);
    printf("%s\n", C_RESET);
    va_end(ap);
}

void con_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("%s! ", C_YELLOW);
    vprintf(fmt, ap);
    printf("%s\n", C_RESET);
    va_end(ap);
}

void con_error(void)
{
    printf("%s✘ %s%s\n", C_RED, err_msg(), C_RESET);
}

int con_result(int rc, const char *ok)
{
    if (rc) con_error();
    else con_ok("%s", ok);
    return rc;
}

void con_pause(void)
{
    char b[8];
    if (!isatty(fileno(stdin))) return;
    printf("%sEnter para seguir...%s", C_DIM, C_RESET);
    con_line(b, sizeof b);
}

static int utf8_len(const char *s)
{
    int n = 0;
    for (; *s; s++) n += ((unsigned char)*s & 0xC0) != 0x80;
    return n;
}

void con_cell(const char *text, int width)
{
    int right = width < 0, w = right ? -width : width, len = utf8_len(text);
    if (len > w)
    {
        int seen = 0;
        for (; *text; text++)
        {
            if (((unsigned char)*text & 0xC0) != 0x80 && ++seen >= w) break;
            putchar(*text);
        }
        fputs("… ", stdout);
        return;
    }
    if (right) printf("%*s", w - len, "");
    fputs(text, stdout);
    printf("%*s", right ? 1 : w - len + 1, "");
}

void con_bar(int64_t value, int64_t max, int width)
{
    int n = max > 0 && value > 0 ? (int)((__int128)value * width / max) : 0;
    if (n > width) n = width;
    if (n == 0 && value > 0) n = 1;
    for (int i = 0; i < width; i++) fputs(i < n ? "█" : "░", stdout);
}

int con_eof(void)
{
    return g_eof;
}

/* Quita el salto final y cambia los caracteres de control por espacios. */
static void clean_line(char *s)
{
    s[strcspn(s, "\r\n")] = '\0';
    for (char *p = s; *p; p++) if ((unsigned char)*p < 32 || *p == 127) *p = ' ';
    size_t n = strlen(s), lead = strspn(s, " ");
    while (n > lead && s[n - 1] == ' ') s[--n] = '\0';
    memmove(s, s + lead, n - lead + 1);
}

int con_line(char *out, size_t size)
{
    char line[2048];
    out[0] = '\0';
    fflush(stdout);
    if (g_eof) return 0;
#ifdef _WIN32
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (GetConsoleMode(in, &mode))
    {
        /* fgets pierde los acentos en la consola de Windows. */
        wchar_t wide[680];
        DWORD got = 0;
        if (!ReadConsoleW(in, wide, 679, &got, NULL) || got == 0 || wide[0] == 0x1A)
        {
            g_eof = 1;
            return 0;
        }
        while (wide[got - 1] != L'\n')
        {
            DWORD more = 0;
            wchar_t rest[128];
            if (!ReadConsoleW(in, rest, 128, &more, NULL) || more == 0) break;
            if (rest[more - 1] == L'\n') break;
        }
        int n = WideCharToMultiByte(CP_UTF8, 0, wide, (int)got, line, sizeof line - 1, NULL, NULL);
        line[n > 0 ? n : 0] = '\0';
        clean_line(line);
        str_copy(out, size, line);
        return 1;
    }
#endif
    if (!fgets(line, sizeof line, stdin))
    {
        g_eof = 1;
        return 0;
    }
    if (!strchr(line, '\n')) for (int c; (c = getchar()) != EOF && c != '\n';) {}
    clean_line(line);
    str_copy(out, size, line);
    return 1;
}

static int ask_raw(const char *label, char *out, size_t size)
{
    printf("  %s: ", label);
    if (!con_line(out, size))
    {
        putchar('\n');
        return 0;
    }
    return strcmp(out, "x") != 0 && strcmp(out, "X") != 0;
}

int ask_text(const char *label, char *out, size_t size, int required)
{
    char line[2048];
    while (ask_raw(label, line, sizeof line))
    {
        if (required && !*line)
        {
            puts("  Este dato es obligatorio (x para cancelar).");
            continue;
        }
        if (strlen(line) >= size)
        {
            printf("  Es muy largo: hasta %d letras.\n", (int)size - 1);
            continue;
        }
        strcpy(out, line);
        return 1;
    }
    return 0;
}

static int ask_parsed(const char *label, int64_t *out, int (*parse)(const char *, int64_t *))
{
    char line[128];
    while (ask_raw(label, line, sizeof line))
    {
        if (parse(line, out) == 0) return 1;
        printf("  %s\n", err_msg());
    }
    return 0;
}

int ask_money(const char *label, int64_t *out)
{
    return ask_parsed(label, out, money_parse);
}
int ask_signed_money(const char *label, int64_t *out)
{
    return ask_parsed(label, out, money_parse_signed);
}
int ask_rate(const char *label, int64_t *ppm)
{
    return ask_parsed(label, ppm, rate_parse);
}
int ask_fx(const char *label, int64_t *micro)
{
    return ask_parsed(label, micro, fx_parse);
}

int ask_money_optional(const char *label, int64_t *out)
{
    char line[128];
    while (ask_raw(label, line, sizeof line))
    {
        if (!*line || money_parse(line, out) == 0) return 1;
        printf("  %s\n", err_msg());
    }
    return 0;
}

int ask_int(const char *label, int min, int max, int dflt, int *out)
{
    char line[64], prompt[256], *end;
    if (dflt >= min) snprintf(prompt, sizeof prompt, "%s [%d]", label, dflt);
    else snprintf(prompt, sizeof prompt, "%s", label);
    while (ask_raw(prompt, line, sizeof line))
    {
        if (!*line && dflt >= min)
        {
            *out = dflt;
            return 1;
        }
        long v = strtol(line, &end, 10);
        if (*line && !*end && v >= min && v <= max)
        {
            *out = (int)v;
            return 1;
        }
        printf("  Escribí un número entre %d y %d.\n", min, max);
    }
    return 0;
}

int ask_datetime(Iso out)
{
    char date[32], hour[32];
    for (;;)
    {
        if (!ask_raw("Fecha dd/mm/aaaa [hoy]", date, sizeof date)) return 0;
        if (!ask_raw("Hora HH:MM [ahora]", hour, sizeof hour)) return 0;
        Iso now;
        int64_t a, b;
        iso_now(now);
        if (iso_from_user(date, hour, out) || iso_epoch(out, &a) || iso_epoch(now, &b))
        {
            printf("  %s\n", err_msg());
            continue;
        }
        if (a <= b) return 1;
        puts("  Esa fecha todavía no llegó. Para el futuro usá recordatorios o proyecciones.");
    }
}

static int ask_fmt(const char *label, char *out, int (*parse)(const char *, char *), int optional)
{
    char line[32];
    while (ask_raw(label, line, sizeof line))
    {
        if (optional && !*line)
        {
            *out = '\0';
            return 1;
        }
        if (parse(line, out) == 0) return 1;
        printf("  %s\n", err_msg());
    }
    return 0;
}

int ask_date(const char *label, Ymd out)
{
    return ask_fmt(label, out, ymd_from_user, 0);
}
int ask_date_optional(const char *label, Ymd out)
{
    return ask_fmt(label, out, ymd_from_user, 1);
}
int ask_month(const char *label, Ym out)
{
    return ask_fmt(label, out, ym_from_user, 0);
}

int ask_yes(const char *label)
{
    char line[16], prompt[300];
    snprintf(prompt, sizeof prompt, "%s (s/n)", label);
    while (ask_raw(prompt, line, sizeof line))
    {
        if (!strcmp(line, "s") || !strcmp(line, "S")) return 1;
        if (!strcmp(line, "n") || !strcmp(line, "N")) return 0;
    }
    return 0;
}

int ask_choice(const char *label, const char *const *options, int n, int dflt, int *out)
{
    for (int i = 0; i < n; i++) printf("   %2d. %s\n", i + 1, options[i]);
    if (!ask_int(label, 1, n, dflt + 1, out)) return 0;
    (*out)--;
    return 1;
}

void con_menu(const char *title, const MenuItem *items, int n, void (*header)(void), const char *exit_label)
{
    static int from_submenu; /* al volver de un submenú no hay nada que leer */
    while (!con_eof())
    {
        if (g_color) fputs("\033[2J\033[H", stdout);
        con_title(title);
        if (header) header();
        putchar('\n');
        for (int i = 0; i < n; i++) printf("  %s%2d%s  %s\n", C_CYAN, i + 1, C_RESET, items[i].label);
        printf("  %s 0%s  %s\n", C_CYAN, C_RESET, exit_label);
        int choice;
        if (!ask_int("Opción", 0, n, -1, &choice) || choice == 0)
        {
            from_submenu = 1;
            return;
        }
        from_submenu = 0;
        items[choice - 1].run();
        if (!con_eof() && !from_submenu) con_pause();
    }
}
