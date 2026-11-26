# 《程序设计基础》课程设计项目报告

**项目名称：** C-LISP —— 一个用纯 C 语言实现的 TUI LISP 解释器  
**选题星级：** 5 星（题目 6：TUI "C-LISP" 解释器）  
**学生姓名：** 袁炳俊　**学号：** 202612211403032　**班级：** 计算机科学与技术 3 班

---

## 1. 项目概述

在看到 5 星课程设计的 10 道题目时，我本来一开始想写迷宫的，但后来想到我写过迷宫相关的题，于是换了一个。至于为什么选择这题，主要是想挑战一下——之前一直没接触过解释器相关的内容，平时写代码每次都是直接拿上别人的就直接用了，从来没拆开看过「一门语言从字符串变成可执行结果，中间到底发生了什么」。

LISP 最特别的地方在于它的语法就是它的数据结构（S-表达式，代码即数据）：例如 `(+ 1 (* 2 3))`，读进内存之后本身就是一棵由 `cons` 节点串起来的链表树。本项目基于 **纯 C 语言（C11 标准）**，完整构建了 `Read → Eval → Print → Loop`（REPL）执行闭环，支持多参算术、比较运算、列表操作、`quote` / `if` / `define` / `lambda` / `begin` 五种特殊形式、递归函数、高阶函数 `map` 以及词法闭包。

在工程结构上，我将底层解析与求值内核和终端界面完全拆开，共用同一套核心代码提供两套前端：
1. **`bin/lispi.exe`（行模式 REPL）**：零第三方依赖，支持交互式求值、PowerShell 管道批量回归测试，以及用于直接观察语法树的 `:ast` 调试指令。
2. **`bin/lispi-tui.exe`（ncursesw 全屏 TUI）**：满足 5 星题目要求的全屏终端交互界面，支持历史记录滚动回显、底部命令行输入以及 Windows 下的 UTF-8 中文正常显示。

---

## 2. 系统全景设计

### 2.1 项目架构与五层研发演进

本项目采用模块化多文件结构，将公共头文件、单职责源码、中间目标文件、最终可执行文件、测试脚本与报告图源分目录隔离：

```text
C_LISP/                       # 项目根目录
├── bin/                      # 编译生成的可执行文件
│   ├── lispi.exe             #   行模式 REPL
│   └── lispi-tui.exe         #   ncursesw 全屏 TUI
├── build/                    # 中间目标文件（.o），支持增量编译
├── include/
│   └── lisp.h                # 唯一公共头文件：Value、Env 与各模块接口声明
├── src/
│   ├── main.c                # 行模式 REPL 主循环（含 :ast 调试命令）
│   ├── tui.c                 # ncursesw 全屏交互界面（纯 UI，不含求值逻辑）
│   ├── reader.c              # Read  ：词法扫描 + 递归下降语法解析（源码 → AST）
│   ├── eval.c                # Eval  ：特殊形式、词法闭包、Apply 与 12 个内置函数
│   ├── print.c               # Print ：Value → S-表达式文本
│   ├── value.c               # Value 构造/存取与全局错误通道（lisp_set_error）
│   └── env.c                 # 词法环境：单向绑定链表 + parent 嵌套作用域
├── data/
│   └── test_suite.lisp       # 综合功能测试语料（算术/列表/递归/闭包/高阶函数）
├── docs/
│   └── report.md             # 本课程设计报告
├── 03_Diagrams_Raw/          # 架构图与流程图 Mermaid 源文件
│   ├── call_hierarchy.mmd
│   └── algorithm_flow.mmd
├── Makefile                  # 自动化构建：all / tui / run / clean
└── README.md                 # 项目说明与编译运行指引
```

各目录职责分工如下：

| 目录 | 存放内容 | 设计理由 |
| --- | --- | --- |
| `include/` | 唯一的 `lisp.h` | 作为模块间契约，所有 `.c` 仅依赖该头文件，降低耦合 |
| `src/` | 7 个单职责 `.c` 文件 | 按 Read / Eval / Print / Env / Value / UI 解耦，便于逐层手写与定位问题 |
| `build/` | `.o` 目标文件 | 配合 `Makefile` 增量编译，修改单个模块无需全量重编 |
| `bin/` | 最终可执行文件 | 产物与源码隔离，`mingw32-make clean` 可一键清理 |
| `data/` | `.lisp` 测试脚本 | 测试语料与源码分离，便于每次改完代码做管道回归验证 |
| `03_Diagrams_Raw/` | `.mmd` 原始图源 | 报告架构图与流程图可追溯到原始文本源码 |

为了避免一开始陷入「所有模块堆在一起无法调试」的困境，我将整个研发过程拆成 **5 层小步推进**：

| 迭代阶段 | 目标模块 | 核心实现内容 | 阶段验收方式 |
| --- | --- | --- | --- |
| Layer 1 | `reader.c` | 跳过空白与 `;` 注释，实现数字、字符串、符号与嵌套括号的递归下降解析 | 在 `main.c` 中用 `:ast (+ 1 (* 2 3))` 验证建树与打印结果 |
| Layer 2 | `eval.c` + `env.c` | 实现数字/字符串/`nil` 自求值与沿 `parent` 链的符号查找 | 预先在环境注册 `x`、`nil`、`t`，验证符号查表与未定义报错 |
| Layer 3 | `eval.c` | 手写 `quote`、`if`、`define`（变量形态）、`lambda`、`begin` 五种特殊形式 | 测试条件分支求值与无 `else` 分支时的 `nil` 边界 |
| Layer 4 | `eval.c` | 编写 `eval_list` 实参求值与 `apply` 形参-实参环境绑定 | 跑通匿名函数调用 `((lambda (x) x) 42)` 与词法闭包 `make-adder` |
| Layer 5 | `eval.c` + `tui.c` | 补齐 12 个内置函数（`L_BUILTIN`）、`define` 形态二脱糖与全屏 TUI 适配 | 用 `data/test_suite.lisp` 回归跑通 `fact`/`fib`/`len`/`map` 与 TUI 中文界面 |

### 2.2 IPO 处理模型

| 阶段 | 输入 (Input) | 处理 (Process) | 输出 (Output) |
| --- | --- | --- | --- |
| Read（读入） | 终端输入文本 `"(+ 1 (* 2 3))"` | `reader.c` 跳过空白与 `;` 注释，递归下降构建 `cons` 链表树 | `Value*` 指向的 AST（失败返 `NULL` 并写错误通道） |
| Eval（求值） | AST + 全局/局部 `Env*` | `eval.c` 区分自求值、符号查表、特殊形式与函数应用（`eval_list` + `apply`） | 求值结果 `Value*`（数字/列表/闭包等） |
| Print（打印） | 结果 `Value*` | `print.c`（或 `tui.c` 纯内存格式化）递归输出原子与括号列表 | 终端显示 `7` |
| Loop（循环） | 单轮输出结束 | `main.c` / `tui.c` 等待下一行，遇 `exit`/`(exit)`/EOF 退出 | 行模式直接结束；TUI 调 `endwin()` 恢复终端 |

- **核心变量**：`Value *form`（解析得到的 AST 根节点）、`Env *global`（已注册 12 个内置函数与 `t`/`nil` 的顶层环境）、`Value *val`（求值结果）。
- **核心指针**：`cons.car` / `cons.cdr`（S-表达式链表骨架）、`Value.env`（闭包捕获的词法作用域）、`Env.parent`（指向外层作用域链）。

### 2.3 函数调用层次图

```mermaid
graph TD
    Main["main / tui: REPL 主循环"] --> Reg["register_builtins: 注册 12 个内置函数与 t/nil"]
    Main --> Read["read_form: 源码字符串 → AST"]
    Main --> Eval["eval: AST + Env → Value"]
    Main --> Print["print_value / value_to_string: Value → 文本"]

    Read --> Tok["词法: skip_ws / read_number / read_string / read_symbol"]
    Read --> Parse["递归下降: read_list 遇 '(' 递归构造 cons 链"]

    Eval --> Lookup["env_get: 沿 parent 链查符号绑定"]
    Eval --> Special["特殊形式: quote / if / define / lambda / begin"]
    Eval --> EvalList["eval_list: 逐个求值实参链表"]
    Eval --> Apply["apply: 统一分派 L_BUILTIN 与 L_LAMBDA"]

    Apply --> Builtin["内置函数: + - * / = < > cons car cdr list null?"]
    Apply --> Closure["词法闭包: env_new(fn->env) → 绑形参 → do_begin"]

    subgraph 支撑层
      Val["value.c: v_num / v_cons / v_lambda / v_builtin / 错误通道"]
      EnvM["env.c: env_new / env_def / env_get"]
    end
    Parse --> Val
    Eval --> EnvM
    Reg --> EnvM
    Reg --> Val
```

（原始 Mermaid 源文件见 `03_Diagrams_Raw/call_hierarchy.mmd`）

在划分模块时，我刻意让 `main.c` 和 `tui.c` 只做「读一行字符串 → 调 `read_form` → 调 `eval` → 打印结果」的薄壳，不掺杂任何求值逻辑。这样一来，前期我可以在纯文本行模式下直接用 `Get-Content data\test_suite.lisp | .\bin\lispi.exe` 做批量测试，等内核完全稳定后再把同一套引擎挂进 `ncursesw` 全屏界面，UI 排错和内核排错互不干扰。

### 2.4 数据结构全集

整个解释器围绕 `include/lisp.h` 与 `src/env.c` 中的两个核心递归结构体展开：

```c
/* 1. 值对象：用「类型标签 + union」实现动态类型系统 */
typedef enum {
    L_NIL,    /* () 或 nil */
    L_NUM,    /* 数字（课程里够用 double） */
    L_STR,    /* 字符串 "..." */
    L_SYM,    /* 符号 foo */
    L_CONS,   /* cons 格：car / cdr */
    L_LAMBDA, /* 闭包：参数表 + 函数体 + 定义时的环境 */
    L_BUILTIN /* 内置函数：C 函数指针 */
} LType;

typedef Value *(*BuiltinFn)(Value *args);

struct Value {
    LType type;
    Env  *env;                             /* 仅 L_LAMBDA 用：定义那一刻的环境 */
    union {
        double num;
        char  *str;                        /* L_STR / L_SYM 共用 */
        struct { Value *car, *cdr; } cons; /* L_CONS */
        struct { Value *params, *body; } fn; /* L_LAMBDA */
        BuiltinFn builtin;                 /* L_BUILTIN */
    } u;
};

/* 2. 词法环境（src/env.c）：本层绑定链表 + 外层父环境指针 */
typedef struct Binding {
    char           *name;
    Value          *val;
    struct Binding *next;
} Binding;

typedef struct Env {
    Binding *vars;
    Env     *parent;
} Env;
```

**我自己的理解（如何串起「代码」与「环境」）：**  
先将代码拆成一个个的小块，做出一个个的链表节点（`Value` 里的 `L_CONS`），最后通过环境内的函数将它们首尾衔接串起来，以此储存在环境中。求值时只需要拿着语法树去环境 `Env` 的 `Binding` 单向链表里，顺着 `parent` 父链一路查找并执行对应函数即可。

**结构体之间的指针关联如下：**
- `Value.u.cons.car` 与 `Value.u.cons.cdr` 自引用形成二叉树/单链表，表达嵌套 S-表达式；
- `Value.u.fn.params` 与 `Value.u.fn.body` 指向已解析好的 AST 链表，避免重复解析函数体；
- `Value.env`（仅 `L_LAMBDA` 使用）指向创建闭包那一刻的 `Env*`，使函数返回后仍能访问定义时的外层变量；
- `Env.vars` 指向本层 `Binding` 变量链表头，`Env.parent` 指向外层 `Env*`（顶层全局环境为 `NULL`）。

---

## 3. 核心算法与逻辑深度拆解

### 3.1 核心求值流程图（Eval–Apply 循环）

```mermaid
flowchart TD
    Start(["eval(form, env)"]) --> Type{"form 类型?"}
    Type -- "L_NIL / L_NUM / L_STR" --> RetSelf["自求值：直接返回 form"]
    Type -- "L_SYM" --> Lookup{"env_get(env, name) 找到?"}
    Lookup -- 否 --> ErrSym["lisp_set_error: 未定义符号，返回 NULL"]
    Lookup -- 是 --> RetBind["返回绑定的 Value*"]
    Type -- "L_CONS" --> Head{"car 是特殊形式?"}
    Head -- quote --> DoQuote["原样返回第二项，不求值"]
    Head -- if --> DoIf["先 eval 条件；非 nil 求值 then，否则求值 else"]
    Head -- define --> DoDef["变量定义或 (define (f x) ...) 脱糖为闭包，env_def 写入"]
    Head -- lambda --> DoLam["捕获当前 env，v_lambda 构造闭包"]
    Head -- begin --> DoBeg["依次 eval 每项，返回最后一项结果（空则 nil）"]
    Head -- 否 --> Call["eval(car) 得 fn，eval_list(cdr) 得实参链"]
    Call --> ApplyType{"apply(fn, args): fn 类型?"}
    ApplyType -- "L_BUILTIN" --> DoBI["直接调用 C 函数指针 fn->u.builtin(args)"]
    ApplyType -- "L_LAMBDA" --> DoClo["env_new(fn->env) → 形参实参配对绑定 → do_begin(body)"]
    ApplyType -- 其他 --> ErrCall["lisp_set_error: 非可调用函数，返回 NULL"]
```

（原始 Mermaid 源文件见 `03_Diagrams_Raw/algorithm_flow.mmd`）

以两个典型表达式为例，走一遍核心求值轨迹：
1. **嵌套算术 `(* (+ 1 2) 3)`**：`read_form` 构造出 `(* . ((+ 1 2) . (3 . nil)))`。`eval` 发现头符号 `*` 不是特殊形式，于是先 `eval("*", env)` 从全局环境拿到 `L_BUILTIN(bi_cheng)`；接着调用 `eval_list` 对实参链表逐项求值：第一项 `(+ 1 2)` 递归求值为 `3`，第二项 `3` 自求值为 `3`，拼成实参表 `(3 3)`；最后 `apply` 识别出 `L_BUILTIN`，直接执行 `bi_cheng((3 3))` 返回 `v_num(9)`。
2. **词法闭包 `((make-adder 10) 32)`**：调用 `(make-adder 10)` 时，`apply` 创建子环境 `E1`（`E1->parent = global`）并写入绑定 `k = 10`；随后执行函数体 `(lambda (x) (+ x k))`，`do_lambda` 返回 `L_LAMBDA` 并把 `E1` 存进 `v->env`。当 `(make-adder 10)` 返回后，再对 `32` 调用该闭包，`apply` 通过 `env_new(fn->env)` 创建以 `E1` 为父环境的新环境 `E2` 并绑定 `x = 32`。求值 `(+ x k)` 时，`env_get(E2, "x")` 在本层命中 `32`，`env_get(E2, "k")` 顺着 `E2->parent` 在 `E1` 命中 `10`，最终算出 `42`。

### 3.2 手写核心模块的研发细节与个人理解

这部分记录我在亲手编写 `reader.c`（124 行）和 `eval.c`（278 行）时的具体设计取舍与突破点：

1. **`reader.c` 的扫描游标与尾插法建表**
   - **单一静态游标 `static const char *p`**：在解析嵌套括号 `(+ 1 (* 2 3))` 时，如果把当前扫描位置作为函数参数传来传去，每层递归都要传递 `const char **p`。我在文件作用域维护一个静态指针 `p`，`read_form` 入口统一赋值，内部 `skip_ws`、`read_list`、`read_string`、`read_number`、`read_symbol` 直接推进 `p`，递归返回时父层自然接着子层停下的位置继续读。
   - **`read_list` 的头尾双指针尾插法**：读括号列表时如果用头插法，结果会反序；因此我在 `read_list()` 里维护 `al`（表头）和 `ar`（表尾）两个指针，每解析出一个子元素 `ls`，就包成新节点 `call = v_cons(ls, v_nil())`，通过 `set_cdr(ar, call)` 接到尾部再移动 `ar`，保证元素顺序与输入完全一致。
   - **`read_number` 的数字/符号消歧**：`strtod(p, &end)` 会尽可能读取前缀数字。如果输入 `123abc`，直接信任 `strtod` 会错误地把它拆成数字 `123` 和符号 `abc`。因此我在 `read_number()` 中加了 `if (*end && !is_delim(*end)) return NULL;`，确保数字后面必须紧跟空白、括号或字符串结尾，否则退回给 `read_symbol()` 当作完整符号处理。

2. **`eval.c` 的设计难点——终于想通「环境里的函数」为何存在**
   - **卡壳与顿悟**：开发过程中最卡壳的时候，是刚了解解释器原理的时候，经常搞不清环境内的函数和该函数存在的意义；而最爽的时候，则是第一个模块在我手中成功运行的时候。直到我亲手把 `L_BUILTIN` 和 `register_builtins()` 写通才明白：C 里的 `bi_add` 只是底层执行逻辑，LISP 代码在求值时并不能直接认识 C 函数名；通过 `env_def(env, "+", v_builtin(bi_add))` 把 C 函数指针包装成 `Value` 放进环境后，内置函数在 LISP 世界里就和数字、用户写的 `lambda` 变成了同等级别的「值」。这样 `eval` 不需要写一长串 `if (!strcmp(name, "+")) ... else if (!strcmp(name, "-")) ...`，只需统一查表再交给 `apply` 调度，而且还能直接把函数名作为参数传给 `(map sq ...)`。
   - **为什么 `if` 必须是特殊形式**：如果 `if` 也像普通函数那样先走 `eval_list` 把所有参数都算出来，那么写递归阶乘 `(if (= n 0) 1 (* n (fact (- n 1))))` 时，即使 `n` 已经等于 `0`，`(* n (fact (- n 1)))` 也会被提前求值，导致无限递归直到栈溢出。因此 `do_if()` 必须先只对条件 `tiaojian` 求值，再根据结果决定只递归计算 `YES` 分支还是 `NO` 分支。
   - **`define` 形态二脱糖与极简 `bi_list`**：在 `do_define()` 中，当发现第一个参数本身是 `cons` 列表（即 `(define (fact n) ...)`）时，直接拆出 `car_of(name)` 作为函数名、`cdr_of(name)` 作为形参表，配合剩余的函数体 `rest` 调用 `v_lambda(pame, rest, env)` 脱糖成闭包存入环境；而内置函数 `bi_list(Value *args)` 之所以只需要一行 `return args;`，正是因为实参经过 `eval_list` 之后本身就已经被拼成了一条新的 `cons` 链表。

### 3.3 底层细节与工程权衡

对照 C 语言底层工程要点，本项目的关键技术处理如下：

1. **数据流向轨迹与统一错误通道**  
   整个求值流水线约定：**所有环节统一以 `Value*` 传递正常数据，以 `NULL` 传递失败信号**。`reader.c` 与 `eval.c` 共用 `value.c` 中的静态缓冲区 `g_err[256]`（`lisp_set_error` 写入、`lisp_error` 读取），并在 `include/lisp.h` 为 `lisp_set_error` 加上 GCC 的 `__attribute__((format(printf, 1, 2)))` 属性，让格式化参数遗漏在编译期直接报错。

2. **内存管理策略与动态分配点对照表**  
   由于词法闭包（`L_LAMBDA`）在定义函数返回后依然会长期持有对旧 `Env` 和局部 `Value` 的引用，如果像普通 C 函数那样在退出作用域时贸然 `free` 局部变量，就会立刻产生悬空指针。因此解释器内核采用了教学 LISP 解释器经典的「常驻分配 + 进程退出由 OS 统一回收」策略；而 `tui.c` 中最多保存 200 行的滚动历史缓冲区则在 `hist_add()` 超过上限时主动 `free(g_hist[0])` 防止长时间交互内存增长。全项目动态内存分配点如下：

| 分配函数 | 所在文件 | 分配对象 | 生命周期与释放说明 |
| --- | --- | --- | --- |
| `mk()` | `src/value.c` | `Value` 节点 | 进程常驻，退出时由 OS 统一回收（`v_nil()` 为静态单例，零分配） |
| `dup_str()` | `src/value.c` | 字符串/符号拷贝 | 随所属 `Value` 常驻 |
| `env_new()` | `src/env.c` | `Env` 作用域节点 | 闭包可能长期持有 `fn->env`，故常驻至退出 |
| `env_def()` / `dup_str()` | `src/env.c` | `Binding` 及变量名 | 随所属 `Env` 常驻；同名重定义时原地覆写 `val`，不重复分配 |
| `xstrdup()` | `src/tui.c` | TUI 历史行副本 | 超过 `HIST_MAX`（200 行）时在 `hist_add()` 中主动 `free(g_hist[0])` |

3. **字符串边界与 `\0` 处理**  
   - 在 `reader.c` 的 `read_string()` 中，遇到 `\n` / `\t` / `\\` / `\"` 时手动写入对应转义字符；遇到结束双引号 `"` 时显式补上字符串结束符 `bot[n] = '\0'` 后再调用 `v_str(bot)`；若在闭合前遇到源码结束符 `'\0'`，则立即报错 `"字符串未闭合"` 并返回 `NULL`。
   - 在 `read_symbol()` 中，每次写入前都检查 `if (n < (int)sizeof(bot) - 1)` 防止符号过长越界，循环结束后显式追加 `bot[n] = '\0'`。
   - 在 `value.c` 和 `env.c` 的 `dup_str()` 中，统一按 `strlen(s) + 1` 分配内存并 `memcpy(p, s, n)`，确保末尾的 `'\0'` 被完整拷贝。
   - **自查发现的改进点**：在整理报告复查源码时我发现，`read_string()` 的局部缓冲 `char bot[10010]` 漏加了类似 `read_symbol()` 的 `n < (int)sizeof(bot) - 1` 长度上限检查（虽然当前行模式输入缓冲上限为 4096 字节、TUI 为 512 字节，正常输入不会越界，但属于后续应当补齐的防御性边界）。

4. **多文件链接与头文件保护**  
   - 唯一的公共头文件 `include/lisp.h` 顶部使用 `#ifndef LISP_H` / `#define LISP_H` / `#endif` 保护宏，防止多个 `.c` 文件引入时导致 `Value`、`Env` 结构体与枚举重复定义；
   - 所有只在本文件内部使用的辅助函数（如 `reader.c` 的 `read_list`、`eval.c` 的 `bi_*`）和模块内状态变量（`static const char *p`、`static char g_err[256]`）全部加 `static` 限定为内部链接，彻底杜绝多文件符号冲突；
   - `Makefile` 编译行模式 `lispi.exe` 时排除 `tui.c`，编译全屏 `tui` 目标时用 `$(filter-out build/main.o,$(OBJS))` 排除 `main.o`（避免出现两个 `main()` 函数），换入 `tui.o` 并链接 `-lncursesw`。

5. **类型转换与打印精度取舍**  
   数值统一采用 `double` 存储，在 `print.c` 与 `tui.c` 中通过 `x == (double)(long long)x` 且在 `±1e15` 范围内时按 `%.0f` 格式化输出（让 `(+ 1 2)` 打印为 `3` 而不是 `3.0`），兼顾整数显示习惯与浮点除法运算；已知局限是超过 $2^{53}$ 的大整数会因 IEEE 754 双精度尾数位限制出现精度损失。

---

## 4. 调试、反思与问题解决（Debugging）

手写 `reader.c` 和 `eval.c` 的过程中，指针和链表边界出错几乎是家常便饭。下面记录 5 个真实踩坑的排查过程，以及我在整理代码时自查出的 2 处小瑕疵：

### 4.1 【BUG-01】`lisp_set_error` 括号提前闭合导致段错误

实现完符号查找后，在 REPL 里输入一个未定义符号 `foo`，程序没有打印报错信息，而是直接异常退出（段错误）。一开始我以为是 `env_get` 在空环境里访问了野指针，回头逐行检查 `eval.c` 的 `L_SYM` 分支才发现问题出在一对括号上：

```c
// 出错前：右括号提前闭合，sym_name(form) 成了逗号表达式
if (!arg) { lisp_set_error("滚木的符号：%s"), sym_name(form); return NULL; }

// 修复后：把 sym_name(form) 放进参数列表，并在 lisp.h 加上编译期格式检查
if (!arg) { lisp_set_error("滚木的符号：%s", sym_name(form)); return NULL; }
```

出错前 `, sym_name(form)` 变成了 C 语言的逗号表达式而没有传给 `lisp_set_error`，底层 `vsnprintf` 读取 `%s` 时直接从栈上取了垃圾地址解引用。修完括号后，我在 `include/lisp.h` 给 `lisp_set_error` 加上了 `__attribute__((format(printf, 1, 2)))`，让编译器在编译阶段就能把这类变参遗漏直接拦下来。

### 4.2 【BUG-02】`eval` 内层变量遮蔽（Shadowing）导致函数调用崩掉

实现 `apply` 之后，满怀期待地跑了第一句匿名函数 `((lambda (x) x) 42)`，结果程序直接段错误。检查 `eval.c` 的 `L_CONS` 分支后发现，我在外层声明了 `arg` 和 `args` 却没有初始化，进入 `if` 块后又重新声明了一次同名局部变量：

```c
// 出错前：内层 if 块重新定义了 Value *arg / *args，遮蔽了外层变量
Value *arg;
Value *args;
if (form->type == L_CONS) {
    Value *arg = car_of(form);
    Value *args = cdr_of(form);
    ...
}
Value *fn = eval(arg, env);   // 离开 if 块后，这里的 arg 仍是未初始化的垃圾值！

// 修复后：外层初始化为 NULL，内层直接赋值，并对 eval 返回值判空
Value *arg = NULL;
Value *args = NULL;
if (form->type == L_CONS) {
    arg = car_of(form);
    args = cdr_of(form);
    ...
}
Value *fn = eval(arg, env);
if (!fn) return NULL;
```

这个坑让我彻底记住了两件事：千万不要在嵌套代码块里定义和外层同名的变量，而且所有可能失败的 `eval` 返回值必须立刻判空。

### 4.3 【BUG-03】`apply` 参数绑定循环条件与对齐校验写反

刚修完上面那个崩溃，再跑 `((lambda (x) x) 42)` 却直接报错返回 `NULL`，而故意多传参数的 `((lambda (x) x) 1 2)` 反而没有被拦截。我拿着 `p = (x)` 和 `q = (1 2)` 逐行手推 `apply` 里的循环，发现三处逻辑全写反了：

```c
// 出错前：① 取反了 !is_cons(p)；② 循环体忘了推进 p/q；③ 结束用 && 漏了单边剩余
while (!is_cons(p) && is_cons(q)) {
    env_def(call_env, sym_name(car_of(p)), car_of(q));
}
if (!is_nil(p) && !is_nil(q)) { lisp_set_error("形参和实参个数没对齐\n"); return NULL; }

// 修复后：双指针同步推进，任意一边没到 v_nil() 就说明个数不匹配
while (is_cons(p) && is_cons(q)) {
    env_def(call_env, sym_name(car_of(p)), car_of(q));
    p = cdr_of(p);
    q = cdr_of(q);
}
if (!is_nil(p) || !is_nil(q)) { lisp_set_error("形参和实参个数没对齐\n"); return NULL; }
```

在 Lisp 里，空表是用非空的 `v_nil()` 节点表示而不是 C 语言的 `NULL`，双链表同步遍历一定要拿「少参 / 恰好 / 多参」三组最小反例手工过一遍。

### 4.4 【BUG-04】内置函数混淆「实参表 `args`」与「剥壳后的第 1 个实参」

写出这批内置函数后集中测试时，出现了一连串怪现象：`(- 10 3)` 输出 `10`、`(/ 10 2)` 输出 `10`、`(= 3 3)` 报类型错误、`(car (list 1 2 3))` 输出 `(1 2 3)`、`(null? nil)` 输出 `nil` 进而导致列表递归 `(len ...)` 死循环撞上 `(cdr nil)` 报错。

我用 `(car (list 1 2 3))` 和 `(null? nil)` 在草稿纸上画出传进内置函数时的 `args` 内存盒子图，问题一下就暴露了：

```text
调用 (car (list 1 2 3)) 时，eval_list 构造出的实参表 args 外面还套着一层 cons 壳：
  args ──▶ [ car | cdr ] ──▶ nil
             │
             └──▶ (1 2 3)   <-- 这才是真正的第 1 个实参！

调用 (null? nil) 时，args 同样是包含 1 个元素的非空表：
  args ──▶ [ car | cdr ] ──▶ nil
             │
             └──▶ nil       <-- 直接对 args 判 is_nil(args) 必为假，必须判 is_nil(car_of(args))！
```

弄清楚这层「实参外壳」后，我把 `bi_sub`、`bi_chu`、比较运算与表操作函数全部统一按「校验参数个数 → `car_of(args)` 剥第 1 参 → `car_of(cdr_of(args))` 剥第 2 参」重写，并在 `bi_sub` 补齐单参取负 `(- 5) => -5`、在 `bi_chu` 补齐除零拦截。

### 4.5 【BUG-05】实测抓出全屏 TUI 脚手架的三处跨平台隐患

行模式内核跑通全部测试后，我开始测试全屏版本 `bin/lispi-tui.exe`。结果程序一打开，欢迎语中文全显示成了 `M-b~@~TM-b~@~T`，而且输入任何表达式都不返回求值结果。把报错截图与 `tui.c` 逐行对照后，抓出了早期脚手架里的三处隐蔽问题：
1. **错误判断条件恒真**：`tui.c` 里写了 `if (lisp_error() != NULL)`，但 `lisp_error()` 返回的是静态数组 `g_err` 的首地址，永远不为 `NULL`，导致每行输入都被误判为出错并直接 `continue` 跳过了求值；改为 `if (!form)` / `if (!val)` 后求值恢复正常。
2. **Windows 终端默认未启用 UTF-8**：`initscr()` 之前没有调用 `SetConsoleOutputCP(65001)` 和 `setlocale(LC_ALL, ".UTF-8")`，导致 `ncursesw` 把 UTF-8 多字节中文当成 ASCII Meta 字符拆开打印。
3. **`tmpfile()` 权限受限**：早期 `value_to_string()` 依赖 `tmpfile()` 中转输出，在 Windows 非管理员权限下会因为试图在 `C:\` 根目录建临时文件而失败，改为纯内存缓冲区 `fmt_value()` 格式化后彻底解决。

### 4.6 源码自查留存小瑕疵记录

在本次撰写报告并逐行复盘全部源码时，我另外自查出 2 处不影响当前主流程、但值得在后续迭代中修正的小细节（为保持提交源码与实测一致，暂未改动）：
1. `src/reader.c` 的 `read_string()` 使用 `char bot[10010]` 暂存字符串，未像 `read_symbol()` 那样加 `n < (int)sizeof(bot) - 1` 长度保护；
2. `src/eval.c` 第 260 行 `bi_null()` 在参数个数不合法时调用了 `lisp_set_error("参数不对\n")`，但紧接着返回了 `v_nil()` 而不是 `NULL`，这会导致 REPL 打印 `nil` 而非 `eval error`。

---

## 5. AI 协作评估（AI Interaction）

### 5.1 角色分工与代码手写占比

在这次课程设计里，我的想法很明确：**因为有很多自己没接触过的知识，全部使用 AI 写的话自己就接触不到这些知识，无法提升自己的能力；并且自己手写关键部分的话可以巩固自己的数据结构和多文件编程基础，何乐而不为呢？因此本项目核心代码中超过 50% 是本人手写的，AI 只参与了环境的搭建、供我理解 C-LISP 的原理和调试纠错。**

统计实际交付源码（共 8 个文件、886 行）：不含 UI 界面的核心解释器代码共 676 行，其中我亲手编写的 `reader.c`（124 行）和 `eval.c`（278 行）共计 **402 行，占核心代码的 59.5%**，承担了全部词法解析、语法建树、特殊形式、词法闭包和 12 个内置函数的核心逻辑；AI 主要负责工程脚手架搭建、原理解答和反例纠错：

| 模块 | 行数 | 完成方式 | 分工说明 |
| --- | --- | --- | --- |
| 工程目录、`Makefile`、VS Code 配置 | — | AI 搭架子 + 本人验收 | 对齐课程设计交付目录与多文件一键编译调试需求 |
| `lisp.h` / `value.c` / `env.c` / `print.c` / `main.c` | 274 行 | AI 提供基础脚手架 + 本人审读 | 数据构造、作用域链表、行模式 REPL 壳与 `:ast` 调试入口 |
| `reader.c`（词法 + 递归下降） | 124 行 | **本人手写** | 核心解析算法，AI 仅做只读代码审查与反例引导 |
| `eval.c`（求值 + 闭包 + 12 个内置函数） | 278 行 | **本人手写** | 核心求值引擎，逐层手写并用最小反例排错 |
| `tui.c`（ncursesw 全屏界面） | 210 行 | AI 编写 + 本人实测排错 | 实测暴露 UTF-8 乱码与 `tmpfile` 隐患后协同修复 |

### 5.2 贯穿全流程的真实指令（Prompt）与纠偏实录

以下对话指令均直接抓取自本机 DSH（DeepSeek Harness）与 Antigravity 的真实开发记录，贯穿了「吃透骨架 → 手写约束 → 反推结构 → 实测排错」全流程：

1. **阶段一 · 先吃透底层知识与工程骨架（DSH 真实原话）**
   > `定 5★ #6 C-LISP` → `多文件编程原理` → `让我先理解一下先` → `是理解整个项目文件的构造和代码` → `我现在要补一下该项目相关的知识`

   **协作与收获**：定题后我没有急着让 AI 写代码，而是主动要求先补多文件编程原理与相关知识点，先把 `lisp.h`、`value.c`、`env.c` 的结构关系自己看懂再动笔。

2. **阶段二 · 手写核心代码并严守边界（DSH 真实原话）**
   > `以后的代码改错优先提供引导` / `不写在程序中，显示在对话中` / `是不是改过reader.c` / `你在做什么？` → `我在问这个函数怎么完善` / `看看eval`

   **协作与纠偏**：写 `reader.c` 和 `eval.c` 时我始终守住「核心代码只读、不让 AI 代写」的底线——发现 AI 想往源码里写任务书或直接动手改代码时当场叫停纠偏；自己先写出 `read_list()`、`do_lambda()`、`do_define()` 的初版并把代码发给 AI 审阅，只围绕边界和原理追问（如 `v_系列有什么用`、`apply是什么` → `具体作用`），核心逻辑全部自己敲出来。

3. **阶段三 · 第五层选型拍板与具体例子反推内存结构（Antigravity 真实原话）**
   > `L_BUILTIN是什么` → `方案 A` / `static Value *apply(Value *fn, Value *args)是干什么的` / `env_def的作用` / `8 个内置函数的输入格式是什么` / `在(cons 1 (quote (2 3)))使用car_of返回什么` → `那cdr_of呢`

   **协作与收获**：实现内置函数前，先弄清 `L_BUILTIN` 与硬分发的差异，再由我自己拍板选定方案 A；排查 BUG-01 至 BUG-04 时，不是让 AI 直接吐修复代码，而是带着最小表达式 `(cons 1 (quote (2 3)))` 追问 `car_of`/`cdr_of` 的实际返回值，结合 `看看` → `再看看` → `改好了` 逐轮自己改通。

4. **阶段四 · 本机实测排错与反向校验脚手架（DSH + Antigravity 真实原话）**
   > `未定义符号直接崩怎么搞` / `错误: 'ncurses.h' file not found` / `为什么直接编译main.c不行` / 贴出 TUI 乱码运行截图与 `Not a C++ source file (.cpp/.cc/.cxx): D:\c++\C_LISP\src\main.c` 报错日志并说明 `习惯一直只开 D:\c++ 这一个总窗口`

   **协作与纠偏**：调试多文件编译与全屏 TUI 时，先自己在本机跑出真实报错和乱码截图，带着具体环境约束定位到多文件链接机制、`ncursesw` 依赖以及 AI 早期 `tui.c` 脚手架中的 `lisp_error() != NULL`、`tmpfile()` 和缺 `setlocale` 三处隐患，再逐一验证修净。

### 5.3 验证与防幻觉机制

- **编译器零警告红线**：每次改动都必须通过 `gcc -std=c11 -Wall -Wextra` 零警告编译，拒绝带隐式类型转换或未定义行为的代码；
- **用真实运行反向校验 AI 脚手架**：不迷信 AI 写的辅助代码，`tui.c` 就是通过本机实测截图抓出了 3 处隐藏 Bug 并当场修净；
- **回归测试集闭环验证**：每次修改核心模块后，用 `Get-Content data\test_suite.lisp | .\bin\lispi.exe` 对全部核心语法和递归闭包做一键回归验证。

---

## 6. 用户手册与运行演示

### 6.1 环境配置要求

- **操作系统**：Windows 11（纯 C11 实现，亦可在 Linux / macOS 下编译）
- **编译器**：GCC 16.2.0（MSYS2 UCRT64，`D:\c++\MSYS2\ucrt64\bin\gcc.exe`）
- **构建工具**：`mingw32-make`、`pkg-config`
- **外部依赖**：`ncursesw 6.6`（仅全屏 TUI 需要；MSYS2 包 `mingw-w64-ucrt-x86_64-ncurses`）

### 6.2 编译与部署指南

首先在 PowerShell 中将 MSYS2 UCRT64 工具链加入当前终端 `PATH`（VS Code 工程内已配置好，按 `F5` 可直接调试运行）：

```powershell
$env:PATH = "D:\c++\MSYS2\ucrt64\bin;" + $env:PATH
```

**方式一：手动编译指令（`gcc` 直接编译）**

```powershell
# 1. 编译行模式 REPL（无第三方库依赖）
gcc -std=c11 -Wall -Wextra -g -O1 -Iinclude src/main.c src/reader.c src/eval.c src/print.c src/value.c src/env.c -o bin/lispi.exe

# 2. 编译全屏 TUI（需链接 ncursesw，注意排除 main.c）
gcc -std=c11 -Wall -Wextra -g -O1 -Iinclude src/tui.c src/reader.c src/eval.c src/print.c src/value.c src/env.c -o bin/lispi-tui.exe -lncursesw
```

**方式二：Makefile 自动化构建（推荐）**

```powershell
# 编译并运行行模式 REPL
mingw32-make
.\bin\lispi.exe

# 编译并运行全屏 TUI（ncursesw）
mingw32-make tui
.\bin\lispi-tui.exe

# 一键运行综合测试语料
Get-Content data\test_suite.lisp | .\bin\lispi.exe

# 清理中间目标文件与可执行文件
mingw32-make clean
```

### 6.3 核心功能操作说明

| 动作 (Action) | 输入方式 | 预期结果 (Expected Result) |
| --- | --- | --- |
| 启动行模式 REPL | 在终端执行 `.\bin\lispi.exe` | 出现 `lispi> ` 提示符，等待输入 S-表达式 |
| 启动全屏 TUI | 在终端执行 `.\bin\lispi-tui.exe` | 进入 `ncursesw` 全屏界面，上方显示中文欢迎与提示，底部显示 `lispi> ` |
| 表达式求值 | 输入合法 S-表达式（如 `(+ 1 (* 2 3))`）后按回车 | 立刻解析并求值，在下一行打印结果 `7` |
| 查看抽象语法树 | 行模式下输入 `:ast (+ 1 (* 2 3))` 后按回车 | 跳过求值阶段，直接打印解析构造出的 AST 列表 `(+ 1 (* 2 3))` |
| 行内编辑与容错 | TUI 中按 `Backspace` 删除字符；输入错误括号或未定义符号 | 实时退格擦除；语法或求值错误打印 `read error:` / `eval error:`，程序不崩溃 |
| 退出程序 | 输入 `exit`、`quit`（TUI 亦支持 `(exit)`、`Ctrl-C` / `Ctrl-D`） | 行模式正常退出；TUI 自动调用 `endwin()` 恢复终端状态后退出 |

### 6.4 典型使用案例

**案例 A：递归阶乘与语法树观察（行模式 REPL）**
1. **启动程序**：在终端运行 `.\bin\lispi.exe`，看到 `lispi> ` 提示符。
2. **查看语法树**：输入 `:ast (+ 1 (* 2 3))`，确认解析器正确构造嵌套结构 `(+ 1 (* 2 3))`。
3. **定义递归函数**：输入 `(define (fact n) (if (= n 0) 1 (* n (fact (- n 1)))))`，返回 `fact`。
4. **求值验证**：输入 `(fact 10)`，程序递归展开计算并输出 `3628800`。

**案例 B：高阶函数 `map` 与词法闭包（全屏 TUI / REPL 通用）**
1. **定义高阶函数**：依次输入 `(define (map f xs) (if (null? xs) nil (cons (f (car xs)) (map f (cdr xs)))))` 与 `(define (sq x) (* x x))`。
2. **批量映射**：输入 `(map sq (list 1 2 3 4 5))`，屏幕输出 `(1 4 9 16 25)`。
3. **创建闭包**：输入 `(define (make-adder k) (lambda (x) (+ x k)))`，再输入 `(define add10 (make-adder 10))`。
4. **验证闭包状态**：输入 `(add10 32)`，程序通过捕获的词法环境找到 `k = 10` 并输出 `42`。
5. **退出**：输入 `exit` 结束会话。

完整交互回显如下：

```text
lispi> (define (fact n) (if (= n 0) 1 (* n (fact (- n 1)))))
fact
lispi> (fact 10)
3628800
lispi> (define (map f xs) (if (null? xs) nil (cons (f (car xs)) (map f (cdr xs)))))
map
lispi> (define (sq x) (* x x))
sq
lispi> (map sq (list 1 2 3 4 5))
(1 4 9 16 25)
lispi> (define (make-adder k) (lambda (x) (+ x k)))
make-adder
lispi> (define add10 (make-adder 10))
add10
lispi> (add10 32)
42
lispi> exit
```

### 6.5 完整功能测试用例与实测结果

以下 16 组用例均已在 `bin/lispi.exe` 上实测通过（`-Wall -Wextra` 零警告编译，退出码 `0`）：

| 编号 | 测试类别 | 输入表达式 | 预期输出 | 实测结果 |
| --- | --- | --- | --- | --- |
| T01 | 多参算术 | `(+ 1 2 3)` / `(* 2 3 4)` | `6` / `24` | 通过 |
| T02 | 减法与取负 | `(- 10 3 2)` / `(- 5)` | `5` / `-5` | 通过 |
| T03 | 除法与除零拦截 | `(/ 10 2)` / `(/ 10 0)` | `5` / `eval error` | 通过 |
| T04 | 数值比较 | `(= 3 3)` / `(< 2 5)` / `(> 2 5)` | `t` / `t` / `nil` | 通过 |
| T05 | `quote` 引用 | `(quote (1 2 3))` | `(1 2 3)` | 通过 |
| T06 | 列表构造与拆分 | `(cons 1 (list 2 3))` / `(car ...)` / `(cdr ...)` | `(1 2 3)` / `1` / `(2 3)` | 通过 |
| T07 | 空表判断 | `(null? nil)` / `(null? (list 1))` | `t` / `nil` | 通过 |
| T08 | 匿名函数调用 | `((lambda (x y) y) 1 2)` / `((lambda () 99))` | `2` / `99` | 通过 |
| T09 | 实参个数校验 | `((lambda (x) x) 1 2)` | `eval error: 形参和实参个数没对齐` | 通过 |
| T10 | 未定义符号拦截 | `(foo 1)` | `eval error: 滚木的符号：foo` | 通过 |
| T11 | `define` 形态二 + 阶乘 | `(define (fact n) (if (= n 0) 1 (* n (fact (- n 1)))))` → `(fact 10)` | `3628800` | 通过 |
| T12 | 双分支递归 | `(define (fib n) (if (< n 2) n (+ (fib (- n 1)) (fib (- n 2)))))` → `(fib 10)` | `55` | 通过 |
| T13 | 列表递归 | `(define (len xs) (if (null? xs) 0 (+ 1 (len (cdr xs)))))` → `(len (list 10 20 30 40))` | `4` | 通过 |
| T14 | 高阶函数 `map` | `(define (map f xs) ...)` → `(map sq (list 1 2 3 4 5))` | `(1 4 9 16 25)` | 通过 |
| T15 | 词法闭包 | `(define (make-adder k) (lambda (x) (+ x k)))` → `((make-adder 10) 32)` | `42` | 通过 |
| T16 | AST 调试模式 | `:ast (+ 1 (* 2 3))` | `(+ 1 (* 2 3))` | 通过 |

### 6.6 运行演示截图

1. **图 1：VS Code 集成终端行模式 REPL 与 GDB 调试（`04_Screenshots/01-repl.jpg`）**  
   展示多文件工程在 VS Code 下通过 `F5` 启动 GDB 调试，并在集成终端中运行行模式 REPL 计算 `(* (+ 4 2) 4)`。

![行模式 REPL 与 VS Code 调试运行](../04_Screenshots/01-repl.jpg)

2. **图 2：ncursesw 全屏 TUI 交互界面（`04_Screenshots/02-tui.png`）**  
   展示 `bin/lispi-tui.exe` 的全屏终端布局、Windows UTF-8 中文提示正常显示以及底部 `lispi> ` 交互输入。

![ncursesw 全屏 TUI 界面](../04_Screenshots/02-tui.png)

3. **图 3：递归阶乘、高阶函数 `map` 与词法闭包演示（`04_Screenshots/03-demo.png`）**  
   展示在 TUI 界面中连续执行递归阶乘 `(fact 10)`、高阶映射 `(map sq ...)` 与词法闭包 `(add10 32)` 的真实输出。

![递归与高阶函数演示](../04_Screenshots/03-demo.png)

### 6.7 常见问题排查（FAQ）

- **Q：双击 `lispi.exe` 闪退？**  
  A：行模式程序从标准输入读取，请在 PowerShell / 终端中运行，或在 VS Code 中按 `F5` 启动。
- **Q：直接对单个 `main.c` 点「编译运行」报 `undefined reference`？**  
  A：本项目为多文件工程，函数分散在 6 个 `.c` 文件中，必须使用 `mingw32-make` 或 VS Code 左侧调试面板选中 `C-LISP 行模式 / 全屏 TUI` 按 `F5` 构建。
- **Q：编译 TUI 报找不到 `ncurses.h` 或 `-lncursesw`？**  
  A：需在 MSYS2 中安装 `pacman -S mingw-w64-ucrt-x86_64-ncurses`，并确保 `D:\c++\MSYS2\ucrt64\bin` 在 `PATH` 中。

---

## 7. 总结与反思

这是我第二次写多文件编程，也是第一次用 C 写项目。回顾整个开发过程，最卡壳的时候是刚了解解释器原理、经常搞不清环境内的函数和该函数存在的意义；而最爽的时候，则是第一个自己手写的模块在我手中成功运行起来的那一刻。

写完这个项目后，首先感到的是 C 本身没有足够的高性能库，很多功能的实现都得靠手写（动态字符串、单向链表、词法作用域环境、错误通道全部得从零搭出来）；其次是让我感受到了数据结构的重要性，但是数据结构太难了，很多都感觉学了但不会用——我现在的自学进度记录在 [PUNKLORDE STUDY_OS // C++ 与算法自学笔记](https://blog.elysia2233.de5.net/study/index.html#refs)，直到这一次把链表、树、递归、函数指针硬生生塞进同一个解释器里，才算第一次真正把学过的东西用起来；还有就是 C 语言的指针太「阴间」了，变量遮蔽、括号提前闭合、`args` 外壳剥错，动不动就是段错误或死循环。但也正是这几次反复踩坑，逼着我养成了画 cons 盒子图、用最小反例逐层验证的习惯。后续如果继续完善，我会先把自查发现的 `read_string` 缓冲区上限和 `bi_null` 错误返回值补齐，再去尝试加上 `let` / `cond` / `and` / `or` 语法糖、`(load "file.lisp")` 文件加载，以及简单的标记-清除（Mark-and-Sweep）垃圾回收。

---

## 8. 附录（交付包结构与自检清单）

按课程设计要求，最终以本人学号命名根目录打包提交：

```text
202612211403032/
├── 01_Report/
│   ├── 202612211403032_袁炳俊_项目报告.pdf
│   └── 202612211403032_袁炳俊_项目报告.md
├── 02_SourceCode/
│   ├── bin/                          # 执行 mingw32-make clean 后为空
│   ├── include/lisp.h
│   ├── src/*.c
│   ├── data/test_suite.lisp
│   ├── docs/report.md
│   ├── Makefile
│   └── README.md
├── 03_Diagrams_Raw/
│   ├── call_hierarchy.mmd
│   ├── algorithm_flow.mmd
│   ├── call_hierarchy.png
│   └── algorithm_flow.png
├── 04_Screenshots/
│   ├── 01-repl.jpg
│   ├── 02-tui.png
│   └── 03-demo.png
└── 05_AI_Logs/
    └── ai-session.md
```
