/* 词法作用域环境（Env）：单向链表存储变量绑定，支持 parent 嵌套作用域查找。 */
#include "lisp.h"
#include <stdlib.h>
#include <string.h>

typedef struct Binding {
    char *name;
    Value *val;
    struct Binding *next;
} Binding;

typedef struct Env {
    Binding *vars;
    Env *parent;
} Env;

static char *dup_str(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

Env *env_new(Env *parent)
{
    Env *e = calloc(1, sizeof *e);
    if (!e) { fprintf(stderr, "out of memory\n"); exit(1); }
    e->parent = parent;
    return e;
}

void env_def(Env *e, const char *name, Value *v)
{
    for (Binding *b = e->vars; b; b = b->next)
        if (strcmp(b->name, name) == 0) { b->val = v; return; }
    Binding *b = malloc(sizeof *b);
    b->name = dup_str(name);
    b->val = v;
    b->next = e->vars;
    e->vars = b;
}

Value *env_get(Env *e, const char *name)
{
    for (; e; e = e->parent)
        for (Binding *b = e->vars; b; b = b->next)
            if (strcmp(b->name, name) == 0) return b->val;
    return NULL;
}
