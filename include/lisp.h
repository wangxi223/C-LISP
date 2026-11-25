/* C-LISP 解释器 —— 公共头文件
 * 《程序设计基础》课程设计（5★ 题目 6：TUI "C-LISP" 解释器）
 *
 * 定义核心数据结构（Value、Env）及 Read / Eval / Print 各模块公共接口。
 */
#ifndef LISP_H
#define LISP_H

#include <stddef.h>
#include <stdio.h>

typedef enum {
    L_NIL,    /* () 或 nil */
    L_NUM,    /* 数字（课程里够用 double） */
    L_STR,    /* 字符串 "..." */
    L_SYM,    /* 符号 foo */
    L_CONS,   /* cons 格：car / cdr */
    L_LAMBDA, /* 闭包：参数表 + 函数体 + 定义时的环境 */
    L_BUILTIN /* 内置函数：C 函数指针 */
} LType;

typedef struct Env Env;    /* 提前声明：Value 里要存 Env* */
typedef struct Value Value;
typedef Value *(*BuiltinFn)(Value *args);

struct Value {
    LType type;
    Env  *env;                            /* 仅 L_LAMBDA 用：定义那一刻的环境 */
    union {
        double num;
        char  *str;                       /* L_STR / L_SYM 共用 */
        struct { Value *car, *cdr; } cons; /* L_CONS */
        struct { Value *params, *body; } fn; /* L_LAMBDA */
        BuiltinFn builtin;                /* L_BUILTIN */
    } u;
};

/* ---------- 对象构造（value.c） ---------- */
Value *v_nil(void);
Value *v_num(double x);
Value *v_str(const char *s);
Value *v_sym(const char *s);
Value *v_cons(Value *a, Value *b);
Value *v_lambda(Value *params, Value *body, Env *env);   /* 造闭包 */
Value *v_builtin(BuiltinFn fn);                          /* 造内置函数 */

/* ---------- 存取 ---------- */
#define is_nil(v) ((v) == NULL || (v)->type == L_NIL)
#define is_cons(v) ((v) != NULL && (v)->type == L_CONS)
Value *car_of(Value *v);
Value *cdr_of(Value *v);
void   set_car(Value *v, Value *a);   /* 改写 cons 的左半 */
void   set_cdr(Value *v, Value *b);   /* 改写 cons 的右半（拼链表要用） */
char  *sym_name(Value *v);

/* ---------- 词法与语法解析（reader.c） ---------- */
Value *read_form(const char *src);
const char *lisp_error(void);
#ifdef __GNUC__
__attribute__((format(printf, 1, 2)))
#endif
void lisp_set_error(const char *fmt, ...);   /* 统一写入全局错误缓冲区，由 lisp_error() 读取 */

/* ---------- 词法作用域环境（env.c） ---------- */
Env   *env_new(Env *parent);
void   env_def(Env *e, const char *name, Value *v);
Value *env_get(Env *e, const char *name);

/* ---------- 求值与内置函数（eval.c） ---------- */
Value *eval(Value *form, Env *env);
void   register_builtins(Env *env);

/* ---------- 输出打印（print.c） ---------- */
void print_value(Value *v, FILE *out);

#endif /* LISP_H */
