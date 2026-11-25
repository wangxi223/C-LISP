/* 词法与语法解析模块（Read）：将 S-表达式源码字符串解析为 Value 链表树（AST）。
 * 支持空白/逗号/分号注释、嵌套列表、双精度数字、带转义字符串与符号；
 * 解析失败时通过 lisp_set_error() 记录原因并返回 NULL。
 */
#include "lisp.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static const char* p;

static Value *read_value(void);
static void skip_ws();

Value *read_form(const char *src)
{
    (void)src;
    p = src;
    Value* v = read_value();
    if(!v) return NULL;
    skip_ws();
    if(*p == 0) {return v;}
    lisp_set_error("这一行还有多余内容");
    return NULL;
}


static int is_delim(char op)
{
    return op == '(' || op == ')' || op == ' ' || op == '\n' || op == '\r' || op == '\t' || op == ',';
}

static void skip_ws()
{
    for(;;)
    {
        while(*p == '\t' || *p == '\n' || *p == ',' || *p == ' ') {p++;}
        if(*p == ';')
        {
            while(*p && *p != '\n') p++;
            continue;;
        }
        break;
    }
}

static Value* read_list()
{
    p++;
    Value *al = NULL, *ar = NULL;
    for(;;)
    {
        skip_ws();
        if(*p == '\0') {lisp_set_error("未闭合");return NULL;}
        if(*p == ')') {p++; break;}
        Value* ls = read_value();
        if(!ls) return NULL;
        Value* call = v_cons(ls, v_nil());
        if(!al) al = call;
        else set_cdr(ar, call);
        ar = call;
    }
    return al ? al : v_nil();
}

static Value* read_string()
{
    char bot[10010];
    int n = 0;
    p++;
    for(;;)
    {
        if(*p == '\0') { lisp_set_error("字符串未闭合"); return NULL;}
        if(*p == '"')
        {
            p++;
            bot[n] = '\0';
            return v_str(bot);
        }
        if(*p == '\\')
        {
            p++;
            if(*p == 'n') {bot[n] = '\n'; n++; p++; continue;}
            if(*p == 't') {bot[n] = '\t'; n++; p++; continue;}
            if(*p == '\\') {bot[n] = '\\'; n++; p++; continue;}
            if(*p == '"') {bot[n] = '\"'; n++; p++; continue;}
        }
        bot[n] = *p;
        n++;
        p++;
    }
}

static Value* read_number()
{
    char *end;
    double x = strtod(p, &end);
    if(p == end) return NULL;
    if(*end && !is_delim(*end)) return NULL;
    p = end;
    return v_num(x);
}

static Value* read_symbol()
{
    char bot[10010];
    int n = 0;
    while(*p && !is_delim(*p))
    {
        if(n < (int)sizeof(bot) - 1) {bot[n++] = *p;}
        p++;
    }
    bot[n] = '\0';
    return v_sym(bot);
}

static Value* read_value()
{
    skip_ws();
    if(*p == '\0') { lisp_set_error("错误"); return NULL;}
    if(*p == '"') {return read_string();}
    if(*p == ')') { lisp_set_error("意外的右括号"); return NULL;}
    if(*p == '(') {return read_list();}
    Value* v = read_number();
    if(v) return v;
    return read_symbol();
}