/* 求值与内置函数模块（Eval / Apply）：
 *   1. 自求值：数字、字符串、nil
 *   2. 符号查找：沿词法环境链 env_get() 解析
 *   3. 特殊形式：quote / if / define（变量与函数两种形态）/ lambda（词法闭包）/ begin
 *   4. 函数应用：实参求值（eval_list）后统一经 apply() 分派内置函数（L_BUILTIN）与闭包（L_LAMBDA）
 *   5. 内置函数：+ - * / = < > cons car cdr list null? 以及常量 t / nil
 * 求值失败时通过 lisp_set_error() 记录原因并返回 NULL。
 */
#include "lisp.h"
#include <string.h>

static Value* do_if(Value* v, Env* env);
static Value* do_begin(Value* v, Env* env);
static Value* do_lambda(Value* v, Env* env);
static Value* do_define(Value* v, Env* env);
static Value *eval_list(Value *list, Env *env);
static Value *apply(Value *fn, Value *args);

Value *eval(Value *form, Env *env)
{
    (void)form; (void)env;
    if(is_nil(form)) return v_nil();
    if(form->type == L_NIL || form->type == L_STR || form->type == L_NUM) {return form;};
    if(form->type == L_SYM)
    {
        Value* arg = env_get(env, sym_name(form));
        if(!arg) {lisp_set_error("滚木的符号：%s", sym_name(form)); return NULL;}
        return arg;
    }
    Value* arg = NULL;
    Value* args = NULL;
    if(form->type == L_CONS)
    {
        arg = car_of(form);
        args = cdr_of(form);
        if(arg->type == L_SYM)
        {
            const char *name = arg->u.str;
            if(!strcmp(name, "quote")) {return car_of(cdr_of(form));}
            if(!strcmp(name, "if")) {return do_if(args, env);}
            if(!strcmp(name, "define")) {return do_define(args, env);}
            if(!strcmp(name, "lambda")) {return do_lambda(args, env);}
            if(!strcmp(name, "begin")) {return do_begin(args, env);}
        }
    }
    Value* fn = eval(arg, env);
    if(!fn) return NULL;
    Value* fns = eval_list(args, env);
    if(!fns) return NULL;
    return apply(fn, fns);
}

static Value* do_if(Value* v, Env* env)
{
    Value* tiaojian = car_of(v);
    Value* k1 = cdr_of(v);
    if(is_nil(v) || is_nil(k1)) {lisp_set_error("if 错误"); return NULL;}
    Value* YES = car_of(k1);
    Value* NO_buding = cdr_of(k1);
    Value* NO = is_cons(NO_buding) ? car_of(NO_buding) : NULL;
    Value* a = eval(tiaojian, env);
    if(!a)  return NULL;
    if(!is_nil(a)) return eval(YES, env);
    return NO ? eval(NO, env) : v_nil();
}

static Value* do_begin(Value* v, Env* env)
{
    Value* a = v_nil();
    for(Value* p = v; is_cons(p); p = cdr_of(p))
    {
        a = eval(car_of(p), env);
        if(!a) return NULL;
    }
    return a;
}

static Value* do_define(Value* v, Env* env)
{
    Value* name = car_of(v);
    Value* rest = cdr_of(v);
    if(is_cons(name))
    {
        Value *pame = cdr_of(name);
        Value *fn_name = car_of(name);
        env_def(env, sym_name(fn_name), v_lambda(pame, rest, env));
        return fn_name;
    }
    if(name->type != L_SYM) {lisp_set_error("是符号"); return NULL;}
    if(is_nil(rest)) {lisp_set_error("值不存在"); return NULL;}
    Value* val = eval(car_of(rest), env);
    if(!val) {return NULL;}
    env_def(env, sym_name(name), val);
    return name;
}

static Value* do_lambda(Value* v, Env* env)
{
    Value* yuan_s = cdr_of(v);
    Value* ls1 = car_of(v);
    if(!is_nil(ls1) && !is_cons(ls1)) {lisp_set_error("lambda 的参数表应该是列表"); return NULL;}
    if(is_nil(yuan_s) && !is_cons(yuan_s)) {lisp_set_error("lambda 没有函数体"); return NULL;}
    return v_lambda(ls1, yuan_s, env);
}

static Value *eval_list(Value *list, Env *env)
{
    Value* al = NULL;
    Value* ar = NULL;
    Value* a1 = car_of(list);
    Value* a2 = cdr_of(list);
    for(Value* p = list; is_cons(p); p = cdr_of(p))
    {
        Value* ans = eval(a1, env);
        if(ans == NULL) return NULL;
        Value* call = v_cons(ans, v_nil());
        set_cdr(ar, call);
        if(!al) al = call;
        ar = call;
        a1 = car_of(a2);
        a2 = cdr_of(a2);
    }
    return is_nil(al) ? v_nil() : al;
}

static Value *apply(Value *fn, Value *args)
{
    if(fn->type == L_BUILTIN) return fn->u.builtin(args);
    if(fn->type == L_LAMBDA)
    {
        Env* call_env = env_new(fn->env);
        Value* p = fn->u.fn.params;
        Value* q = args;
        while(is_cons(p) && is_cons(q))
        {
            env_def(call_env, sym_name(car_of(p)), car_of(q));
            p = cdr_of(p);
            q = cdr_of(q);
        }
        if(!is_nil(p) || !is_nil(q)) {lisp_set_error("形参和实参个数没对齐\n"); return NULL;}
        return do_begin(fn->u.fn.body, call_env);
    }
    lisp_set_error("不是可调用的函数\n");
    return NULL;
}

static Value *bi_cheng(Value *args)
{
    double sum = 1;
    for(Value* p = args; is_cons(p); p = cdr_of(p))
    {
        Value* q = car_of(p);
        if(q->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
        sum *= q->u.num;
    }
    return v_num(sum);
}

static Value* bi_chu(Value* args)
{
    Value* ls = car_of(args);
    if(ls->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
    double sum = ls->u.num;
    for(Value* p = cdr_of(args); is_cons(p); p = cdr_of(p))
    {
        Value* q = car_of(p);
        if(q->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
        if(q->u.num == 0) {lisp_set_error("除0???\n"); return NULL;}
        sum /= q->u.num;
    }
    return v_num(sum);
}

static Value *bi_add(Value *args)
{
    double sum = 0;
    for(Value* p = args; is_cons(p); p = cdr_of(p))
    {
        Value* q = car_of(p);
        if(q->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
        sum += q->u.num;
    }
    return v_num(sum);
}

static Value *bi_sub(Value *args)
{
    Value* ls = car_of(args);
    if(ls->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
    double sum = ls->u.num;
    for(Value* p = cdr_of(args); is_cons(p); p = cdr_of(p))
    {
        Value* q = car_of(p);
        if(q->type != L_NUM) {lisp_set_error("不是数字\n"); return NULL;}
        sum -= q->u.num;
    }
    if(is_nil(cdr_of(args))) return v_num(-sum);
    return v_num(sum);
}

static Value *bi_dengyu(Value* args)
{
    if(!is_cons(args) || !is_cons(cdr_of(args)) || !is_nil(cdr_of(cdr_of(args)))) {lisp_set_error("错误\n"); return NULL;}
    Value* p = car_of(args);
    Value* q = car_of(cdr_of(args));
    if(p->type != L_NUM || q->type != L_NUM) {lisp_set_error("比较类型错误\n"); return NULL;}
    if(p->u.num == q->u.num) return v_sym("t");
    else return v_nil();
}

static Value *bi_xiaoyu(Value* args)
{
    if(!is_cons(args) || !is_cons(cdr_of(args)) || !is_nil(cdr_of(cdr_of(args)))) {lisp_set_error("错误\n"); return NULL;}
    Value* p = car_of(args);
    Value* q = car_of(cdr_of(args));
    if(p->type != L_NUM || q->type != L_NUM) {lisp_set_error("比较类型错误\n"); return NULL;}
    if(p->u.num < q->u.num) return v_sym("t");
    else return v_nil();
}

static Value *bi_dayu(Value* args)
{
    if(!is_cons(args) || !is_cons(cdr_of(args)) || !is_nil(cdr_of(cdr_of(args)))) {lisp_set_error("错误\n"); return NULL;}
    Value* p = car_of(args);
    Value* q = car_of(cdr_of(args));
    if(p->type != L_NUM || q->type != L_NUM) {lisp_set_error("比较类型错误\n"); return NULL;}
    if(p->u.num > q->u.num) return v_sym("t");
    else return v_nil();    
}

static Value *bi_cons(Value* args)
{
    if(!is_cons(args) || !is_cons(cdr_of(args)) || !is_nil(cdr_of(cdr_of(args)))) {lisp_set_error("错误\n"); return NULL;}
    return v_cons(car_of(args), car_of(cdr_of(args)));
}

static Value *bi_car(Value* args)
{
    if(!is_cons(args) || !is_nil(cdr_of(args))) {lisp_set_error("错误\n"); return NULL;}
    Value* p = car_of(args);
    if(!is_cons(p)) {lisp_set_error("错误\n"); return NULL;}
    return car_of(p);
}

static Value *bi_cdr(Value* args)
{
    if(!is_cons(args) || !is_nil(cdr_of(args))) {lisp_set_error("错误\n"); return NULL;}
    Value* p = car_of(args);
    if(!is_cons(p)) {lisp_set_error("错误\n"); return NULL;}
    return cdr_of(p);
}

static Value *bi_list(Value* args)
{
    return args;
}

static Value *bi_null(Value* args)
{
    if(!is_cons(args) || !is_nil(cdr_of(args))) {lisp_set_error("参数不对\n"); return v_nil();}
    else return is_nil(car_of(args)) ? v_sym("t") : v_nil();
}

void register_builtins(Env *env)
{
    env_def(env, "t", v_sym("t"));
    env_def(env, "nil", v_nil());
    env_def(env, "+", v_builtin(bi_add));
    env_def(env, "-", v_builtin(bi_sub));
    env_def(env, "*", v_builtin(bi_cheng));
    env_def(env, "/", v_builtin(bi_chu));
    env_def(env, "=", v_builtin(bi_dengyu));
    env_def(env, "<", v_builtin(bi_xiaoyu));
    env_def(env, ">", v_builtin(bi_dayu));
    env_def(env, "cons", v_builtin(bi_cons));
    env_def(env, "car", v_builtin(bi_car));
    env_def(env, "cdr", v_builtin(bi_cdr));
    env_def(env, "list", v_builtin(bi_list));
    env_def(env, "null?", v_builtin(bi_null));
}