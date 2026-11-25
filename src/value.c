/* 值对象（Value）的构造、存取与全局错误通道实现。 */
#include "lisp.h"
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

static char *dup_str(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

Value *v_nil(void)
{
    static Value nil = { L_NIL, NULL, { 0 } };
    return &nil;
}

static Value *mk(LType t)
{
    Value *v = malloc(sizeof *v);
    if (!v) { fprintf(stderr, "out of memory\n"); exit(1); }
    memset(v, 0, sizeof *v);
    v->type = t;
    return v;
}

Value *v_num(double x)          { Value *v = mk(L_NUM); v->u.num = x;        return v; }
Value *v_str(const char *s)     { Value *v = mk(L_STR); v->u.str = dup_str(s); return v; }
Value *v_sym(const char *s)     { Value *v = mk(L_SYM); v->u.str = dup_str(s); return v; }
Value *v_cons(Value *a, Value *b){ Value *v = mk(L_CONS); v->u.cons.car = a; v->u.cons.cdr = b; return v; }

Value *v_lambda(Value *params, Value *body, Env *env)
{
    Value *v = mk(L_LAMBDA);
    v->u.fn.params = params;
    v->u.fn.body   = body;
    v->env         = env;
    return v;
}

Value *v_builtin(BuiltinFn fn)
{
    Value *v = mk(L_BUILTIN);
    v->u.builtin = fn;
    return v;
}

Value *car_of(Value *v) { return is_cons(v) ? v->u.cons.car : v_nil(); }
Value *cdr_of(Value *v) { return is_cons(v) ? v->u.cons.cdr : v_nil(); }
void set_car(Value *v, Value *a) { if (is_cons(v)) v->u.cons.car = a; }
void set_cdr(Value *v, Value *b) { if (is_cons(v)) v->u.cons.cdr = b; }

char  *sym_name(Value *v) { return (v && (v->type == L_SYM || v->type == L_STR)) ? v->u.str : ""; }

/* ---- 错误通道：reader / eval 共用一条，main 统一打印 ---- */
static char g_err[256] = { 0 };

const char *lisp_error(void) { return g_err; }

void lisp_set_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_err, sizeof g_err, fmt, ap);
    va_end(ap);
}
