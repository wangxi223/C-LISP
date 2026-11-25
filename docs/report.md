# 《程序设计基础》课程设计项目报告

**项目名称：** C-LISP —— 一个用纯 C 语言实现的 TUI LISP 解释器  
**选题星级：** 5 星（题目 6：TUI "C-LISP" 解释器）  
**学生姓名：** [袁炳俊]　**学号：** [202612211403032]　**班级：** 计算机科学与技术 [3]

---

## 1. 项目概述

LISP 是计算机科学和人工智能历史上最具影响力的编程语言之一，其核心特征是「代码即数据（Homoiconicity）」：程序语法与内存中的数据结构完全同构（S-表达式）。例如 `(+ 1 (* 2 3))` 在内存中就是一棵由 `cons` 节点组成的链表树。

本项目使用**纯 C 语言（C11 标准）**从零实现一个具备词法闭包与高阶函数能力的 LISP 解释器，完整构建 `Read → Eval → Print → Loop`（REPL）执行闭环，并提供两套前端界面（共用同一套解析与求值内核）：

1. **`bin/lispi.exe`（行模式 REPL）**：零第三方依赖，支持标准输入输出、管道自动化测试以及 `:ast` 语法树查看指令。
2. **`bin/lispi-tui.exe`（ncursesw 全屏 TUI）**：满足题目要求的终端全屏交互界面，支持历史回显区、底部命令行输入与 Windows UTF-8 中文显示。

选择这道 5 星题目的核心收获有三点：
1. **将 C 语言核心难点融会贯通**：递归结构体（`struct` + `union`）、递归函数（递归下降解析与 Eval–Apply 互递归）、函数指针（一等内置函数 `BuiltinFn`）以及动态内存管理同时落地。
2. **理解编程语言运行时的本质**：亲手实现词法分析、语法树构造、词法作用域链（`Env` 父链）和词法闭包（`L_LAMBDA` 捕获定义时环境），能够直接运行递归阶乘、斐波那契与高阶函数 `map`。
3. **小步可验证的工程化开发**：借助 `Makefile` 多文件增量编译与自动化测试语料 `data/test_suite.lisp`，每次迭代都能用明确用例验证正确性。

---

## 2. 系统全景设计

### 2.1 项目架构

项目严格遵循模块化目录结构，将源码、头文件、构建产物、测试语料与报告图源分离：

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
| `src/` | 7 个单职责 `.c` 文件 | 按 Read / Eval / Print / Env / Value / UI 解耦，便于定位问题 |
| `build/` | `.o` 目标文件 | 配合 `Makefile` 增量编译，修改单个模块无需全量重编 |
| `bin/` | 最终可执行文件 | 产物与源码隔离，`mingw32-make clean` 可一键清理 |
| `data/` | `.lisp` 测试脚本 | 测试语料与源码分离，便于回归验证 |
| `03_Diagrams_Raw/` | `.mmd` 原始图源 | 报告图表可追溯到原始文本源码 |

### 2.2 IPO 处理模型

| 阶段 | 输入 (Input) | 处理 (Process) | 输出 (Output) |
| --- | --- | --- | --- |
| Read（读入） | 终端输入文本 `"(+ 1 (* 2 3))"` | `reader.c` 跳过空白与 `;` 注释，递归下降构建 `cons` 链表树 | `Value*` 指向的 AST（失败返 `NULL` 并写错误通道） |
| Eval（求值） | AST + 全局/局部 `Env*` | `eval.c` 区分自求值、符号查表、特殊形式与函数应用（`eval_list` + `apply`） | 求值结果 `Value*`（数字/列表/闭包等） |
| Print（打印） | 结果 `Value*` | `print.c`（或 `tui.c` 纯内存格式化）递归输出原子与括号列表 | 终端显示 `7` |
| Loop（循环） | 单轮输出结束 | `main.c` / `tui.c` 等待下一行，遇 `exit`/`(exit)`/EOF 退出 | 行模式直接结束；TUI 调 `endwin()` 恢复终端 |

**核心变量**：`Value *form`（解析得到的 AST）、`Env *global`（已注册 12 个内置函数与 `t`/`nil` 的顶层环境）、`Value *val`（求值结果）。  
**核心指针**：`cons.car` / `cons.cdr`（S-表达式骨架）、`Value.env`（闭包捕获的词法环境）、`Env.parent`（外层作用域链）。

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

### 2.4 数据结构全集

整个解释器围绕两个核心递归结构体展开（与 `include/lisp.h`、`src/env.c` 完全一致）：

```c
/* 1. 值对象：用「类型标签 + union」实现动态类型系统 */
typedef enum {
    L_NIL,    /* () 或 nil */
    L_NUM,    /* 双精度数字 */
    L_STR,    /* 字符串 "..." */
    L_SYM,    /* 符号名 */
    L_CONS,   /* 序对/链表节点：car / cdr */
    L_LAMBDA, /* 词法闭包：参数表 + 函数体 + 定义时环境 */
    L_BUILTIN /* 内置函数：C 函数指针（一等公民） */
} LType;

typedef Value *(*BuiltinFn)(Value *args);

struct Value {
    LType type;
    Env  *env;                                 /* 仅 L_LAMBDA 使用：捕获定义时的作用域 */
    union {
        double num;                            /* L_NUM */
        char  *str;                            /* L_STR / L_SYM 共用 */
        struct { Value *car, *cdr; } cons;     /* L_CONS */
        struct { Value *params, *body; } fn;   /* L_LAMBDA */
        BuiltinFn builtin;                     /* L_BUILTIN */
    } u;
};

/* 2. 词法环境（src/env.c）：本层绑定链表 + 外层父环境指针 */
typedef struct Binding {
    char           *name;
    Value          *val;
    struct Binding *next;
} Binding;

struct Env {
    Binding *vars;    /* 当前作用域的变量链表 */
    Env     *parent;  /* 外层作用域（全局环境为 NULL） */
};
```

**设计亮点**：
- **内置函数一等公民化（`L_BUILTIN`）**：将 `+ - * /` 等 C 函数包装为 `Value` 存入全局 `Env`，使 `apply` 对内置函数和用户 `lambda` 采用完全统一的调用流水线，天然支持 `(define my-add +)`、`(map sq ...)` 等高阶用法。
- **词法作用域与闭包**：`v_lambda` 记录定义瞬间的 `env`，调用时通过 `env_new(fn->env)` 创建子作用域，因此 `(define (make-adder k) (lambda (x) (+ x k)))` 返回的闭包能够持久记住外层参数 `k`。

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

### 3.2 技术难点深度解析

1. **数据流向轨迹（统一返回 `Value*`）**  
   输入 `(* (+ 1 2) 3)` 经 `read_form` 构造出嵌套 `cons` 树后，`eval` 发现头符号 `*` 不是特殊形式：先 `eval("*")` 从全局环境查到 `L_BUILTIN(bi_cheng)`，再经 `eval_list` 递归求值实参 `(+ 1 2)` 得 `3`、`3` 得 `3`，拼成新链表 `(3 3)` 送入 `apply` 调 `bi_cheng` 得到 `v_num(9)`。整条流水线所有环节都以 `Value*` 传递数据、以 `NULL` 传递错误，结构极其规整。

2. **统一错误通道与编译期格式检查**  
   `reader.c` 与 `eval.c` 共用 `value.c` 维护的静态缓冲区 `g_err[256]`（`lisp_set_error` 写入、`lisp_error` 读取），所有失败路径统一返回 `NULL`。同时在 `lisp.h` 为 `lisp_set_error` 增加了 GCC 的 `__attribute__((format(printf, 1, 2)))` 属性，使格式化参数遗漏在编译阶段即可被捕获。

3. **内存管理策略与分配点对照表**  
   由于词法闭包（`L_LAMBDA`）可能在定义函数返回后依然持有对旧 `Env` 和局部 `Value` 的引用，若在函数返回时贸然 `free` 局部环境会导致悬空指针。本项目采用 LISP 教学解释器经典的「常驻分配 + 进程退出统一回收」策略（`tui.c` 的滚动历史缓冲区则采用定长环形淘汰主动 `free`），全项目动态内存分配点如下：

| 分配函数 | 所在文件 | 分配对象 | 生命周期与释放说明 |
| --- | --- | --- | --- |
| `mk()` | `src/value.c` | `Value` 节点 | 进程常驻，退出时由 OS 统一回收（`v_nil()` 为静态单例，零分配） |
| `dup_str()` | `src/value.c` | 字符串/符号拷贝 | 随所属 `Value` 常驻 |
| `env_new()` | `src/env.c` | `Env` 作用域节点 | 闭包可能长期持有 `fn->env`，故常驻至退出 |
| `env_def()` / `dup_str()` | `src/env.c` | `Binding` 及变量名 | 随所属 `Env` 常驻；同名重定义时原地覆写 `val`，不重复分配 |
| `xstrdup()` | `src/tui.c` | TUI 历史行副本 | 超过 `HIST_MAX`（200 行）时在 `hist_add()` 中主动 `free(g_hist[0])` |

4. **多文件链接与双目标构建**  
   `Makefile` 将除 `tui.c` 外的 6 个 `.c` 编为行模式 `lispi.exe`；构建 `tui` 目标时，用 `$(filter-out build/main.o,$(OBJS))` 排除 `main.o`（避免两个 `main()` 冲突），换入 `tui.o` 并链接 `-lncursesw`。同时所有文件内部辅助函数统一加 `static` 限制链接可见性。

5. **类型精度与打印取舍**  
   数字统一用 `double` 存储，`print_num` 判断 `x == (double)(long long)x` 且在 `±1e15` 内时按 `%.0f` 去掉多余小数点（如 `3.0` 打印为 `3`），既兼容浮点运算又不破坏整数显示体验；已知限制是超过 $2^{53}$ 的整数会出现精度损失。

---

## 4. 调试、反思与问题解决（Debugging）

以下 5 条记录均为本项目开发过程中的真实踩坑与排查经过：

### 4.1 【BUG-01】`lisp_set_error` 括号提前闭合导致未定义符号崩溃

- **现象：** REPL 输入未定义符号 `foo`，程序直接异常退出（段错误），未打印报错信息。
- **第一判断：** 以为 `env_get` 在空环境里访问了野指针。
- **排查过程：** 逐行检查 `eval.c` 中 `L_SYM` 分支，发现 `if(!arg) {lisp_set_error("滚木的符号：%s"), sym_name(form); return NULL;}` 一行中，右括号提前闭合。
- **真正原因：** `, sym_name(form)` 变成了 C 语言的逗号表达式而未传给 `lisp_set_error`，底层 `vsnprintf` 读取 `%s` 时从栈上取了垃圾地址解引用。
- **修改方式：** 将右括号移至 `sym_name(form)` 之后，并在 `lisp.h` 为 `lisp_set_error` 增加 `__attribute__((format(printf, 1, 2)))` 让编译器静态检查变参格式。
- **学到什么：** 变参函数在 C 中默认缺乏类型和个数检查，给自定义日志/报错函数加上 `format(printf, ...)` 属性可以把运行时崩溃提前到编译期消灭。

### 4.2 【BUG-02】`eval` 内层变量遮蔽导致函数调用段错误

- **现象：** 实现 `apply` 后运行 `((lambda (x) x) 42)` 直接段错误。
- **第一判断：** 怀疑 `apply` 里 `env_new(fn->env)` 有空指针问题。
- **排查过程：** 检视 `eval.c` 的 `L_CONS` 分支，发现外层声明了 `Value *arg; Value *args;`（未初始化），而 `if (form->type == L_CONS)` 内部又写了 `Value *arg = car_of(form); Value *args = cdr_of(form);`。
- **真正原因：** 内层同名变量遮蔽（shadowing）了外层变量；离开 `if` 块后，外层仍为未初始化的垃圾指针，直接传入 `eval(arg, env)` 触发段错误。
- **修改方式：** 去掉内层重复类型声明，对外层变量赋值，并在调用 `apply` 前对 `fn` 和 `fns` 补充 `if (!fn) return NULL;` 判空保护。
- **学到什么：** 切忌在嵌套块内定义与外层同名的局部变量，且所有可能失败的 `eval` 调用返回值都必须立即判空。

### 4.3 【BUG-03】`apply` 参数绑定循环条件与对齐判断写反

- **现象：** 运行 `((lambda (x) x) 42)` 直接报错返回 `NULL`；运行 `((lambda (x) x) 1 2)`（实参多传）反而没有拦截。
- **第一判断：** 以为 `eval_list` 构造出的实参链表有问题。
- **排查过程：** 对照 `eval_list` 和 `apply` 逐行演练 `p = (x)`、`q = (1 2)` 的指针变化，发现三处问题叠加：① 循环条件误写了 `while (!is_cons(p) && is_cons(q))`；② 循环体漏了 `p = cdr_of(p); q = cdr_of(q);`；③ 结束校验用了 `&&`（两边都非空才报），漏掉了「一边空另一边剩」的情况。
- **真正原因：** Lisp 空表用非空的 `v_nil()` 节点表示而非 C 的 `NULL`，且对齐校验必须判断「任意一边未到头（`!is_nil(p) || !is_nil(q)`）」。
- **修改方式：** 改为 `while (is_cons(p) && is_cons(q))` 同步推进双指针，循环后用 `if (!is_nil(p) || !is_nil(q))` 拦截参数个数不匹配。
- **学到什么：** 处理两条链表同步遍历时，一定要用「少参 / 恰好 / 多参」三组最小反例手工走一遍边界。

### 4.4 【BUG-04】内置函数混淆「实参表 `args`」与「剥壳后的第 1 个实参」

- **现象：** `(- 10 3)` 输出 `10`、`(/ 10 2)` 输出 `10`、`(= 3 3)` 报类型错误、`(car (list 1 2 3))` 输出 `(1 2 3)`、`(null? nil)` 输出 `nil` 导致列表递归 `(len ...)` 死循环撞上 `(cdr nil)` 报错。
- **第一判断：** 怀疑 `eval_list` 没有正确求值列表参数。
- **排查过程：** 用 `(- 10 3)` 和 `(null? nil)` 做最小复现，画出传进内置函数的 `args` 内存图：调 `(car (list 1 2 3))` 时，`args` 是外层套着实参壳的 `((1 2 3))`；调 `(null? nil)` 时，`args` 是包含 1 个元素 `nil` 的非空表 `(nil)`。
- **真正原因：** 多个内置函数直接对 `args`（或对已剥出的数字 `ls`）取 `cdr_of` / 判 `is_nil`，忘了先用 `car_of(args)` 剥出第 1 个实参、用 `car_of(cdr_of(args))` 剥出第 2 个实参。
- **修改方式：** 统一按「校验参数个数 → `car_of(args)` 取第 1 参 → `car_of(cdr_of(args))` 取第 2 参」重写 `bi_sub`/`bi_chu`/比较与表操作函数，并在 `bi_sub` 补齐单参取负 `(- 5) => -5`、在 `bi_chu` 补齐除零拦截。
- **学到什么：** 写 LISP 内置函数时务必分清「参数列表本身」和「列表里的第 $k$ 个参数」，画一张 2 格的 cons 盒子图比凭空想靠谱得多。

### 4.5 【BUG-05】全屏 TUI（ncursesw）跳过求值与 Windows 中文乱码

- **现象：** 首次编出 `lispi-tui.exe` 运行后，欢迎语中文显示为 `M-b~@~TM-b~@~T`，且输入任何表达式都不返回求值结果。
- **第一判断：** 以为是 Windows 终端字体不支持中文。
- **排查过程：** 检查 `tui.c` 发现三个跨平台问题：① 错误判断写了 `if (lisp_error() != NULL)`，而 `lisp_error()` 返回静态数组地址永远非 `NULL`，导致每行输入都被误判出错直接 `continue`；② `initscr()` 前未调用 `SetConsoleOutputCP(65001)` 与 `setlocale(LC_ALL, ".UTF-8")`，导致 `ncursesw` 把 UTF-8 字节按 ASCII Meta 字符打印；③ `value_to_string()` 使用 `tmpfile()`，在 Windows 非管理员权限下会因无法在 `C:\` 建文件而失败。
- **修改方式：** 将错误判断改为 `if (!form)` / `if (!val)`；在 `initscr()` 前显式设置 UTF-8 代码页与 locale；用纯内存缓冲 `fmt_value()` 替换 `tmpfile()`。
- **学到什么：** C 标准库接口在 Windows 与 Linux 下的行为存在差异（如 `tmpfile()` 与控制台代码页），跨平台代码应尽量使用纯内存缓冲并显式初始化字符编码。

---

## 5. AI 协作评估（AI Interaction）

### 5.1 角色分工

| 模块 | 完成方式 | 说明 |
| --- | --- | --- |
| 目录结构、`Makefile`、VS Code 配置 | AI 搭架子 + 本人验收 | 对齐课程设计交付目录与多文件一键编译调试需求 |
| `value.c` / `env.c` / `print.c` / `main.c` | AI 提供基础脚手架 + 本人审读 | 数据构造、作用域链表与 REPL 壳代码 |
| `reader.c`（词法 + 递归下降） | **本人手写** | 核心解析算法，AI 仅做只读代码审查与反例引导 |
| `eval.c`（求值 + 闭包 + 12 个内置函数） | **本人手写** | 核心求值引擎，逐层手写并用最小反例排错 |
| `tui.c`（ncursesw 全屏界面） | AI 协助排错与优化 | 修复 Windows UTF-8 中文显示与 `tmpfile` 兼容性 |
| 综合测试与调试记录 | 本人 + AI 回归验证 | 见第 4 节与第 6 节实测结果 |

### 5.2 高效向 AI 提问的实践方法

1. **先问原理再做架构选型**：实现内置函数前，主动询问 `L_BUILTIN` 的含义及与硬分发的差异，确认「内置函数一等公民化」方案后再让 AI 补充 `lisp.h` / `value.c` 脚手架。
2. **用「只指出反例、不代改代码」保持主导权**：写 `eval.c` 时不让 AI 直接吐完整代码，而是每次写完一层请 AI 给出失败反例（如 `((lambda (x) x) 1 2)`、`(- 10 3)`），自己定位修改后再复测。
3. **直接贴真实截图与终端原文**：TUI 中文乱码和 VS Code `build.ps1` 报错时，直接贴上完整报错日志和窗口截图，一步定位到 `setlocale` 和工作区根目录问题。

### 5.3 验证与防幻觉机制

- **每次改动必过 `gcc -Wall -Wextra` 零警告**：拒绝任何带未定义行为或隐式告警的代码。
- **用真实运行输出反向校验脚手架**：在验收 `lispi-tui.exe` 时，通过实际运行截图暴露了早期脚手架 `tui.c` 中 `lisp_error() != NULL`、`tmpfile()` 和缺 UTF-8 locale 三处隐患并当场修净。
- **回归测试集自动化验证**：通过 `Get-Content data\test_suite.lisp | .\bin\lispi.exe` 对全部核心语法和递归闭包做一键回归测试。

---

## 6. 用户手册与运行演示

### 6.1 环境配置要求

- **操作系统**：Windows 11（纯 C11 实现，亦可在 Linux / macOS 下编译）
- **编译器**：GCC 16.2.0（MSYS2 UCRT64，`D:\c++\MSYS2\ucrt64\bin\gcc.exe`）
- **构建工具**：`mingw32-make`、`pkg-config`
- **外部依赖**：`ncursesw 6.6`（仅全屏 TUI 需要；MSYS2 包 `mingw-w64-ucrt-x86_64-ncurses`）

### 6.2 编译与运行

```powershell
# 1. 将 MSYS2 UCRT64 加入当前终端 PATH（VS Code 中已自动配置，F5 可直接运行）
$env:PATH = "D:\c++\MSYS2\ucrt64\bin;" + $env:PATH

# 2. 编译并运行行模式 REPL（无外部依赖）
mingw32-make
.\bin\lispi.exe

# 3. 编译并运行全屏 TUI（ncursesw）
mingw32-make tui
.\bin\lispi-tui.exe

# 4. 一键跑综合测试语料
Get-Content data\test_suite.lisp | .\bin\lispi.exe

# 5. 清理构建产物
mingw32-make clean
```

### 6.3 完整功能测试用例与实测结果

以下 16 组用例均已在 `bin/lispi.exe` 上实测通过（0 warning 编译，退出码 0）：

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

### 6.4 典型交互演示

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

### 6.5 运行演示截图

1. **图 1：VS Code 集成终端行模式 REPL 与 GDB 调试（`04_Screenshots/01-repl.jpg`）**

![行模式 REPL 与 VS Code 调试运行](../04_Screenshots/01-repl.jpg)

2. **图 2：ncursesw 全屏 TUI 交互界面（`04_Screenshots/02-tui.png`）**

![ncursesw 全屏 TUI 界面](../04_Screenshots/02-tui.png)

3. **图 3：递归阶乘、高阶函数 `map` 与词法闭包演示（`04_Screenshots/03-demo.png`）**

![递归与高阶函数演示](../04_Screenshots/03-demo.png)

### 6.6 常见问题排查（FAQ）

- **Q：双击 `lispi.exe` 闪退？**  
  A：行模式程序从标准输入读取，请在 PowerShell / 终端中运行，或在 VS Code 中按 `F5` 启动。
- **Q：直接对单个 `main.c` 点「编译运行」报 `undefined reference`？**  
  A：本项目为多文件工程，函数分散在 6 个 `.c` 文件中，必须使用 `mingw32-make` 或 VS Code 左侧调试面板选中 `C-LISP 行模式 / 全屏 TUI` 按 `F5` 构建。
- **Q：编译 TUI 报找不到 `ncurses.h` 或 `-lncursesw`？**  
  A：需在 MSYS2 中安装 `pacman -S mingw-w64-ucrt-x86_64-ncurses`，并确保 `D:\c++\MSYS2\ucrt64\bin` 在 `PATH` 中。

---

## 7. 总结与反思

通过从零手写 C-LISP 解释器，我第一次把课堂上学到的指针、结构体、联合体、链表、函数指针和递归串成了一个真正能运行程序的系统：

1. **最深的理解是「递归数据结构与递归函数互为镜像」**：`Value` 里的 `cons` 是递归定义，`read_list`、`eval`、`print_value` 也全部顺着同一套递归结构展开；把内置函数设计成 `L_BUILTIN` 放进环境后，整套 `eval → eval_list → apply` 的结构一下变得非常统一。
2. **最大的成长在于排查问题的能力**：从最初看到段错误无从下手，到学会用最小反例（比如单独测 `(- 10 3)`、`(null? nil)`）拆解指针每一步的指向，再到借助编译器 `-Wall -Wextra` 与 `format(printf)` 属性提前拦截低级错误。
3. **后续可拓展方向**：若继续完善，可以加入 `let` / `cond` / `and` / `or` 语法糖、`(load "file.lisp")` 脚本加载功能，以及简单的标记-清除（Mark-and-Sweep）垃圾回收器与尾调用优化。

---

## 8. 附录（交付包结构与自检清单）

按课程设计要求，最终以**学号**命名根目录打包提交：

```text
[学号]/
├── 01_Report/
│   ├── [学号]_[姓名]_项目报告.pdf
│   └── [学号]_[姓名]_项目报告.md
├── 02_SourceCode/
│   ├── include/lisp.h
│   ├── src/*.c
│   ├── data/test_suite.lisp
│   ├── docs/report.md
│   ├── Makefile
│   └── README.md
├── 03_Diagrams_Raw/
│   ├── call_hierarchy.mmd
│   └── algorithm_flow.mmd
├── 04_Screenshots/
│   ├── 01-repl.png
│   ├── 02-tui.png
│   └── 03-demo.png
└── 05_AI_Logs/
    └── ai-session.md
```

**提交前自检：**
- [x] `mingw32-make clean && mingw32-make` 零警告通过
- [x] `mingw32-make tui` 零警告通过且 Windows UTF-8 中文显示正常
- [x] 报告内容与真实代码、Mermaid 源文件 `03_Diagrams_Raw/*.mmd` 完全一致
- [x] 3 张本机运行截图已归档至 `04_Screenshots/` 并嵌入第 6.5 节
- [ ] 填入封面姓名、学号、班级，按需导出 PDF
- [ ] 导出本对话或关键协作记录到 `05_AI_Logs/`
