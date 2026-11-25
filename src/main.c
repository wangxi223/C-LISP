/* 行模式 REPL 主循环：读入一行 → 语法解析 → 环境求值 → 打印结果。 */
#include "lisp.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    char line[4096];
    Env *global = env_new(NULL);
    register_builtins(global);

    for (;;) {
        fputs("lispi> ", stdout);
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) break;

        size_t n = strlen(line);
        while (n && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = 0;
        if (n == 0) continue;
        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) break;

        /* 调试指令：输入 ":ast <expr>" 仅执行语法解析并打印 AST，跳过求值阶段。 */
        if (strncmp(line, ":ast", 4) == 0) {
            const char *src = line + 4;
            while (*src == ' ') src++;
            Value *form = read_form(src);
            if (!form) { fprintf(stderr, "read error: %s\n", lisp_error()); continue; }
            print_value(form, stdout);
            fputc('\n', stdout);
            continue;
        }

        Value *form = read_form(line);
        if (!form) { fprintf(stderr, "read error: %s\n", lisp_error()); continue; }

        Value *val = eval(form, global);
        if (!val) { fprintf(stderr, "eval error: %s\n", lisp_error()); continue; }

        print_value(val, stdout);
        fputc('\n', stdout);
    }
    return 0;
}
