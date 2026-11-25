# C-LISP —— 5★ 课程设计（题目 6：TUI "C-LISP" 解释器）

用纯 C（C11）实现的一套 LISP 解释器，完整覆盖 `Read → Eval → Print → Loop` 闭环，提供行模式与全屏 TUI 两个交互入口（共用同一套解析与求值引擎）：

- `bin/lispi.exe` —— 行模式 REPL（零外部依赖，支持管道批处理与 `:ast` 调试指令）
- `bin/lispi-tui.exe` —— ncursesw 全屏 TUI（支持 UTF-8 中文显示、历史回显与底部输入栏）

## 支持特性

- **数据类型**：`nil`、双精度数字、`string`（支持 `\n` `\t` `\"` `\\` 转义）、`symbol`、`cons` 列表、`lambda` 词法闭包、`builtin` 一等内置函数
- **特殊形式**：`quote`、`if`、`define`（变量定义与 `(define (f x) ...)` 函数简写）、`lambda`、`begin`
- **内置函数（12 个）**：`+`、`-`、`*`、`/`、`=`、`<`、`>`、`cons`、`car`、`cdr`、`list`、`null?`（含常量 `t`、`nil`）

## 快速开始

```powershell
# 确保 MSYS2 UCRT64 工具链在 PATH 中
$env:PATH = "D:\c++\MSYS2\ucrt64\bin;" + $env:PATH

mingw32-make          # 编译行模式 REPL → bin/lispi.exe
mingw32-make run      # 编译并运行行模式
mingw32-make tui      # 编译全屏 TUI → bin/lispi-tui.exe
.\bin\lispi-tui.exe   # 运行全屏 TUI（输入 exit / (exit) 或 Ctrl-D 退出）
mingw32-make clean    # 清理 build/ 与 bin/
```

运行内置综合测试集：

```powershell
Get-Content data\test_suite.lisp | .\bin\lispi.exe
```

## 目录结构

| 路径 | 职责 |
| --- | --- |
| `include/lisp.h` | 公共头文件：`Value` / `Env` 数据结构与各模块接口声明 |
| `src/main.c` | 行模式 REPL 入口（含 `:ast` 语法树调试命令） |
| `src/tui.c` | ncursesw 全屏 TUI 交互界面（纯输入输出，复用求值引擎） |
| `src/reader.c` | **Read**：词法扫描 + 递归下降解析，将源码转为 AST |
| `src/eval.c` | **Eval / Apply**：特殊形式、词法闭包、实参求值与 12 个内置函数 |
| `src/print.c` | **Print**：S-表达式与点对格式化输出 |
| `src/value.c` | `Value` 构造/存取与全局统一错误通道（`lisp_set_error` / `lisp_error`） |
| `src/env.c` | 词法作用域环境（单向链表 + `parent` 父环境链） |
| `data/test_suite.lisp` | 综合功能测试语料（算术、列表、递归、闭包、高阶函数） |
| `docs/report.md` | 课程设计项目报告（1–8 章完整版） |
| `03_Diagrams_Raw/` | 报告架构图与流程图 Mermaid 源文件 |

## 已知限制

- 数字统一用 `double` 表示：在 $2^{53}$ 范围内的整数运算精确，超出后存在浮点精度损失。
- 采用进程常驻分配策略（未实现垃圾回收 GC），课程规模交互会话完全满足需求。
- 暂未支持尾调用优化（TCO），极深递归会受 C 调用栈深度限制。
