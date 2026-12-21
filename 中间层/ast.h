#ifndef MINIC_AST_H
#define MINIC_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 前后端共用的语法树，见 spec.md 第 3.2 节。
 * 前端建树，后端从 AST_PROGRAM 开始只读遍历。调用方通过 frontend.h
 * 的 ast_free 一次释放整棵树，包括节点、列表和名字。
 * 例如 return 3 + 4; 对应的树是
 *
 *       AST_RETURN
 *          | value
 *       AST_BINOP (+)
 *       / left    \ right
 *   AST_NUM (3)   AST_NUM (4)
 */

/* 1. kind 决定当前节点使用下面 union 里的哪个字段。 */
typedef enum {
    AST_PROGRAM, AST_FUNC, AST_BLOCK, AST_DECL, AST_ASSIGN, AST_RETURN,
    AST_NUM, AST_VAR, AST_UNARY, AST_BINOP,
    AST_PARAM, AST_ARRAY_DECL, AST_ARRAY_REF, AST_IF, AST_WHILE, AST_CALL
} AstKind;

/* 2. 单字符运算符沿用字符值。双字符运算符单独编号，避免把 <= 拆成两次运算。
 * + 和 - 是一元还是二元运算，由 AST_UNARY 和 AST_BINOP 区分。 */
typedef enum {
    AST_OP_ADD = '+', AST_OP_SUB = '-', AST_OP_MUL = '*',
    AST_OP_BIT_AND = '&', AST_OP_BIT_OR = '|', AST_OP_BIT_XOR = '^',
    AST_OP_BIT_NOT = '~', AST_OP_NOT = '!',
    AST_OP_LT = '<', AST_OP_GT = '>',
    AST_OP_LE = 256, AST_OP_GE, AST_OP_EQ, AST_OP_NE,  /* <=  >=  ==  != */
    AST_OP_AND, AST_OP_OR                             /* &&  || */
} AstOp;

typedef struct Ast Ast;

/* 3. 列表按源码顺序排列。空列表的数量为 0，指针可以为 NULL。
 * 函数、形参、全局和局部标量、数组按声明顺序从 1 连续编号，0 无效。
 * 同名的内外层变量使用不同 id。引用沿用声明的 id，后端据此分配位置。
 *
 * bits 表示结果位宽。变量、数组元素和调用为 64，比较和逻辑运算为 32。
 * 算术和位运算的 bits 等于 calc_bits。逻辑与、或仍按各自操作数判真并短路。
 * 即使作为语句，AST_CALL 也保留 64 位结果类型。完整规则见 spec.md 3.2。 */
struct Ast {
    AstKind kind;
    unsigned line, column;  /* 源码行号、列号，均从 1 开始 */
    unsigned bits;          /* 表达式的结果位宽为 32 或 64，其他节点填 0 */
    unsigned calc_bits;     /* 一元取操作数位宽，二元取较宽者，其他节点填 0 */

    union {
        /* AST_PROGRAM 保存顶层声明和函数，AST_BLOCK 保存块内声明和语句。 */
        struct {
            const Ast *const *items;
            size_t count;
        } list;

        /* AST_FUNC 的 params 按定义顺序指向各个 AST_PARAM。 */
        struct {
            const char *name;
            size_t param_count;
            const Ast *body;          /* AST_BLOCK */
            unsigned id;
            const Ast *const *params;
            size_t local_count;       /* 含嵌套块的局部声明，不含形参 */
        } func;

        struct {                      /* AST_PARAM */
            unsigned id;
            const char *name;
            size_t position;          /* 第一个形参的序号为 1 */
        } param;

        struct {                      /* AST_DECL，如 long a = 3; */
            unsigned id;
            /* 局部保留表达式。全局为折叠后的 64 位 AST_NUM，
             * 省略全局初值才用 NULL，表示 0。 */
            const Ast *init;
            bool is_global;
            const char *name;
        } decl;

        struct {                      /* AST_ARRAY_DECL，如 long buf[4]; */
            unsigned id;
            const char *name;
            size_t length;            /* 元素个数，必须大于 0 */
            int64_t init;             /* 全局数组各元素的初值，当前规定为 0 */
        } array_decl;

        /* 语句 */
        struct {                      /* AST_ASSIGN，如 buf[i] = x; */
            const Ast *lhs;           /* AST_VAR 或 AST_ARRAY_REF */
            const Ast *rhs;           /* 要写入的表达式 */
        } assign;

        struct {                      /* AST_IF */
            const Ast *cond;
            const Ast *then_branch;
            const Ast *else_branch;   /* 省略 else 时为 NULL */
        } if_stmt;

        struct { const Ast *cond, *body; } while_stmt;  /* AST_WHILE */
        const Ast *value;                               /* AST_RETURN，必须有返回值 */

        /* 表达式 */
        /* AST_NUM 的源码负号另建一元节点，折叠后的全局初值可以为负。 */
        int64_t number;
        unsigned id;                                    /* AST_VAR，引用变量或形参 */
        struct { unsigned id; const Ast *index; } array_ref;  /* AST_ARRAY_REF，如 buf[i] */

        struct {                      /* AST_CALL，如 add(a, 7) */
            unsigned id;              /* 目标函数的 id */
            const Ast *const *args;   /* 实参表达式，按从左到右的顺序存放 */
            size_t arg_count;
        } call;

        /* 例如 long x 与 5 比较时，x < 5 的 calc_bits 为 64，bits 为 32。 */
        struct { AstOp op; const Ast *operand; } unary;       /* AST_UNARY */
        struct { AstOp op; const Ast *left, *right; } binary; /* AST_BINOP */
    };
};

#endif
