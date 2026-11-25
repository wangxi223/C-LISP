/* S-表达式打印模块：支持原子、规范列表及点对（improper list）格式化输出。 */
#include "lisp.h"

static void print_num(double x, FILE *out)
{
    if (x == (double)(long long)x && x > -1e15 && x < 1e15)
        fprintf(out, "%.0f", x);
    else
        fprintf(out, "%g", x);
}

void print_value(Value *v, FILE *out)
{
    if (is_nil(v)) { fputs("nil", out); return; }
    switch (v->type) {
    case L_NUM: print_num(v->u.num, out); break;
    case L_SYM: fputs(v->u.str, out); break;
    case L_STR: fprintf(out, "\"%s\"", v->u.str); break;
    case L_LAMBDA: fputs("#<lambda>", out); break;
    case L_BUILTIN: fputs("#<builtin>", out); break;
    case L_CONS: {
        fputc('(', out);
        print_value(car_of(v), out);
        /* 用 p 一路往后走；收尾要检查 p（最后停下的那一格），
         * 而不是 v 的 cdr —— 否则 (1 2) 会被打成 (1 2 . (2)) */
        Value *p = cdr_of(v);
        while (is_cons(p)) {
            fputc(' ', out);
            print_value(car_of(p), out);
            p = cdr_of(p);
        }
        if (!is_nil(p)) { fputs(" . ", out); print_value(p, out); }
        fputc(')', out);
        break;
    }
    default: fputs("?", out); break;
    }
}
