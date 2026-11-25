/* C-LISP 全屏 REPL（ncursesw）—— 课程设计 5★ 题目 6 TUI 界面
 *
 * 负责终端全屏绘制与交互输入输出，复用 reader.c / eval.c 核心求值引擎。
 *
 * 编译：mingw32-make tui
 * 运行：bin\lispi-tui.exe          （退出：(exit) / exit / Ctrl-C / Ctrl-D）
 *
 * 依赖：ncursesw（MSYS2 包名 mingw-w64-ucrt-x86_64-ncurses）
 */

#include <locale.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "lisp.h"

#define LINE_MAX_LEN 512
#define HIST_MAX     200

static char *g_hist[HIST_MAX];   /* 已经输出的历史（含输入回显） */
static int   g_nhist = 0;

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static void hist_add(const char *s)
{
    if (g_nhist == HIST_MAX) {
        free(g_hist[0]);
        memmove(g_hist, g_hist + 1, sizeof(char *) * (HIST_MAX - 1));
        g_nhist--;
    }
    g_hist[g_nhist++] = xstrdup(s);
}

/* 把 Value 格式化进内存缓冲区（不用 tmpfile，避免 Windows 下无 C:\ 写权限导致失败） */
static void fmt_append(char *buf, size_t cap, size_t *pos, const char *s)
{
    while (*s && *pos + 1 < cap) buf[(*pos)++] = *s++;
    buf[*pos] = '\0';
}

static void fmt_value(Value *v, char *buf, size_t cap, size_t *pos)
{
    char tmp[64];
    if (is_nil(v)) { fmt_append(buf, cap, pos, "nil"); return; }
    switch (v->type) {
    case L_NUM:
        if (v->u.num == (double)(long long)v->u.num && v->u.num > -1e15 && v->u.num < 1e15)
            snprintf(tmp, sizeof(tmp), "%.0f", v->u.num);
        else
            snprintf(tmp, sizeof(tmp), "%g", v->u.num);
        fmt_append(buf, cap, pos, tmp);
        break;
    case L_SYM: fmt_append(buf, cap, pos, v->u.str); break;
    case L_STR:
        fmt_append(buf, cap, pos, "\"");
        fmt_append(buf, cap, pos, v->u.str);
        fmt_append(buf, cap, pos, "\"");
        break;
    case L_LAMBDA:  fmt_append(buf, cap, pos, "#<lambda>"); break;
    case L_BUILTIN: fmt_append(buf, cap, pos, "#<builtin>"); break;
    case L_CONS: {
        Value *p = cdr_of(v);
        fmt_append(buf, cap, pos, "(");
        fmt_value(car_of(v), buf, cap, pos);
        while (is_cons(p)) {
            fmt_append(buf, cap, pos, " ");
            fmt_value(car_of(p), buf, cap, pos);
            p = cdr_of(p);
        }
        if (!is_nil(p)) {
            fmt_append(buf, cap, pos, " . ");
            fmt_value(p, buf, cap, pos);
        }
        fmt_append(buf, cap, pos, ")");
        break;
    }
    default: fmt_append(buf, cap, pos, "?"); break;
    }
}

static const char *value_to_string(Value *v)
{
    static char buf[LINE_MAX_LEN];
    size_t pos = 0;
    buf[0] = '\0';
    fmt_value(v, buf, sizeof(buf), &pos);
    return buf;
}

static void draw(void)
{
    int rows = LINES - 1;    /* 最后一行留给输入 */
    int i, start;

    erase();
    start = (g_nhist > rows) ? g_nhist - rows : 0;
    for (i = start; i < g_nhist; i++) {
        mvaddnstr(i - start, 0, g_hist[i], -1);
    }
    move(rows, 0);
    attron(A_BOLD);
    printw("lispi> ");
    attroff(A_BOLD);
    refresh();
}

/* 读一行：返回 NULL 表示要退出 */
static int read_line(char *out, int cap)
{
    int len = 0, ch;
    int y = LINES - 1, x = 7;   /* 7 = "lispi> " 的长度 */

    out[0] = '\0';
    move(y, x);
    curs_set(1);

    for (;;) {
        ch = getch();
        if (ch == ERR) continue;

        if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            out[len] = '\0';
            return 1;
        }
        if (ch == 3 || ch == 4) {              /* Ctrl-C / Ctrl-D */
            return 0;
        }
        if (ch == KEY_BACKSPACE || ch == 127 || ch == 8) {
            if (len > 0) {
                len--;
                x--;
                mvaddch(y, x, ' ');
                move(y, x);
                refresh();
            }
            continue;
        }
        if (ch >= 32 && ch < 127 && len < cap - 1 && x < COLS - 1) {
            out[len++] = (char)ch;
            addch(ch);
            x++;
        }
    }
}

int main(void)
{
    char line[LINE_MAX_LEN];
    Env *env;

#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
    if (!setlocale(LC_ALL, ".UTF-8")) {
        setlocale(LC_ALL, "");
    }

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(1);

    env = env_new(NULL);
    register_builtins(env);
    hist_add("C-LISP 0.1 —— 输入 (exit) 或 Ctrl-D 退出");
    hist_add("试试：(+ 1 2)    (* (+ 1 2) 3)    (define x 42)");
    hist_add("Ciallo～(∠・ω )⌒☆");

    while (1) {
        char echo[LINE_MAX_LEN + 16];
        Value *form, *val;

        draw();
        if (!read_line(line, sizeof(line))) break;

        snprintf(echo, sizeof(echo), "lispi> %s", line);
        hist_add(echo);

        if (strcmp(line, "") == 0) continue;
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0 || strcmp(line, "(exit)") == 0) break;

        form = read_form(line);
        if (!form) {
            snprintf(echo, sizeof(echo), "read error: %s", lisp_error());
            hist_add(echo);
            continue;
        }
        val = eval(form, env);
        if (!val) {
            snprintf(echo, sizeof(echo), "eval error: %s", lisp_error());
            hist_add(echo);
            continue;
        }
        hist_add(value_to_string(val));
    }

    endwin();
    return 0;
}