#ifndef MINIC_BACKEND_INTERNAL_H
#define MINIC_BACKEND_INTERNAL_H

#include "codegen.h"
#include <stdio.h>

enum { SLOT_BYTES = 8, Y86_MEMORY = 8192, MAX_WORDS = Y86_MEMORY / SLOT_BYTES, REG_ARGS = 4 };

/* 用前端分配的 id 查位置。同名变量可以有不同的 id。
 * 函数记录它及其最深子调用合计占用的字节数，供调用者计算栈峰值。 */
typedef struct {
    unsigned id;
    const Ast *decl;
    int offset;                  /* 参数和局部量相对 %rbp 的字节偏移 */
    size_t stack_bytes;          /* 仅函数使用 */
} Symbol;

typedef struct {
    const char *source;
    FILE *out;
    CodegenOptions opts;
    bool failed;
    size_t pc;                   /* 已输出机器码和数据的字节数 */
    unsigned next_label, exit_label;

    Symbol *symbols;             /* 全局声明、当前函数的形参和可见的局部变量 */
    size_t count, capacity;

    /* 每个函数先走一遍函数体确定大小，再写序言和正文。 */
    bool planning;
    size_t slots;                /* 形参副本和已遇到的局部变量 */
    size_t temp_base, temps;     /* 临时区的起始槽号、同时占用的最大槽数 */
    size_t child_bytes;          /* 栈参数和被调用函数共同占用的最大字节数 */
} Backend;

/* codegen.c。bytes 是机器指令长度，汇编标签占 0 字节。 */
bool cg_error(Backend *g, const Ast *node, const char *message);
#if defined(__clang__)
__attribute__((format(printf, 3, 4)))
#elif defined(__GNUC__)
__attribute__((format(gnu_printf, 3, 4)))
#endif
void cg_emit(Backend *g, size_t bytes, const char *format, ...);
unsigned cg_label(Backend *g);
void cg_mark(Backend *g, unsigned label);

/* layout.c */
bool cg_layout_program(Backend *g, const Ast *program);
bool cg_bind(Backend *g, const Ast *n, unsigned id, int offset, size_t stack_bytes);
const Symbol *cg_find(Backend *g, const Ast *n, unsigned id);
int cg_temp(Backend *g, size_t held);
bool cg_frame(Backend *g, const Ast *fn, size_t *frame);

/* call.c */
bool cg_function(Backend *g, const Ast *fn, size_t *stack_bytes);
bool cg_call(Backend *g, const Ast *call, size_t held);

/* expr.c。held 表示外层表达式已经占用的临时槽数。 */
bool cg_expr(Backend *g, const Ast *n, size_t held);
bool cg_array_address(Backend *g, const Ast *n, size_t held, int *displacement);
const Symbol *cg_scalar(Backend *g, const Ast *n);
bool cg_branch(Backend *g, const Ast *n, size_t held, bool on_true, unsigned target);

/* stmt.c */
bool cg_stmt(Backend *g, const Ast *n);

/* opt.c。只在相应开关开启时使用。 */
bool cg_constant_mul(Backend *g, const Ast *n, size_t held, bool *handled);
bool cg_bottom_loop(Backend *g, const Ast *loop);
void cg_cmov(Backend *g, const char *condition);

#endif
