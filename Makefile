# C-LISP —— 5★ 课程设计（蒋巍巍老师《程序设计基础》）
#
# 目录结构对齐报告模板 2.1：
#   include/ 头文件      src/ 源文件      build/ 中间产物(.o)
#   bin/ 可执行文件      data/ 资源       docs/ 报告与图源     03_Diagrams_Raw/ 图原始文件
#
# 常用命令（make 用的是 MSYS 的 sh，命令按 POSIX 写）：
#   mingw32-make            编译行模式 REPL → bin/lispi.exe
#   mingw32-make run        编译并运行
#   mingw32-make tui        编译全屏 REPL（ncurses）→ bin/lispi-tui.exe
#   mingw32-make clean      清理 build/ 与 bin/

CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -g -O1 -Iinclude
SRCDIR   := src
BUILDDIR := build
BINDIR   := bin

# tui.c 需要 ncurses，只在 tui 目标里参与编译
SRCS   := $(filter-out $(SRCDIR)/tui.c,$(wildcard $(SRCDIR)/*.c))
HDRS   := $(wildcard include/*.h)
OBJS   := $(patsubst $(SRCDIR)/%.c,$(BUILDDIR)/%.o,$(SRCS))
BIN    := $(BINDIR)/lispi.exe

NC_CFLAGS := $(shell pkg-config --cflags ncursesw 2>/dev/null)
NC_LIBS   := $(shell pkg-config --libs ncursesw 2>/dev/null)
TUI_BIN   := $(BINDIR)/lispi-tui.exe
# tui.c 自带 main()，所以全屏版要排掉 main.o，否则多个 main
TUI_OBJS  := $(filter-out $(BUILDDIR)/main.o,$(OBJS))

all: $(BIN)

$(BIN): $(OBJS)
	@mkdir -p $(BINDIR)
	$(CC) $(OBJS) -o $@

$(BUILDDIR)/%.o: $(SRCDIR)/%.c $(HDRS)
	@mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) -c $< -o $@

tui: $(TUI_BIN)

$(TUI_BIN): $(TUI_OBJS) $(BUILDDIR)/tui.o
	@mkdir -p $(BINDIR)
	$(CC) $(TUI_OBJS) $(BUILDDIR)/tui.o -o $@ $(NC_LIBS)

$(BUILDDIR)/tui.o: $(SRCDIR)/tui.c $(HDRS)
	@mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) $(NC_CFLAGS) -c $< -o $@

run: $(BIN)
	./$(BIN)

clean:
	rm -rf $(BUILDDIR) $(BINDIR)

.PHONY: all tui run clean