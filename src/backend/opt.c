#include "internal.h"

/* 只识别没有副作用的常量，包括 -3、+4L。用无符号数求绝对值，避免取负溢出。 */
static bool factor(const Ast *n, uint64_t *magnitude, bool *negative)
{
    bool negate = false;
    while (n && n->kind == AST_UNARY &&
           (n->unary.op == AST_OP_ADD || n->unary.op == AST_OP_SUB)) {
        if (n->unary.op == AST_OP_SUB)
            negate = !negate;
        n = n->unary.operand;
    }
    if (!n || n->kind != AST_NUM)
        return false;
    *negative = (n->number < 0) != negate;
    uint64_t raw = (uint64_t)n->number;
    *magnitude = n->number < 0 ? 0 - raw : raw;
    return true;
}

bool cg_constant_mul(Backend *g, const Ast *n, size_t held, bool *handled)
{
    const Ast *operand = n->binary.left;
    uint64_t k;
    bool negative;
    *handled = false;
    if (!factor(n->binary.right, &k, &negative)) {
        if (!factor(n->binary.left, &k, &negative))
            return true;
        operand = n->binary.right;
    }

    /* 从最高位往低位构造乘积。每位翻倍一次，位值为 1 时再加原值。
     * 如 5 = 101，依次算 x、2x、4x、5x。展开过长则沿用通用乘法。 */
    uint64_t high = 1;
    unsigned ops = negative ? 3 : 0;
    while (high <= k / 2) {
        ops += (k & high) ? 2 : 1;
        high *= 2;
    }
    /* 展开用的寄存器指令每条 2 字节。限制在通用乘法循环的 64 字节以内。 */
    if (k && k != high)
        ++ops;  /* 保存原来的 x */
    if (ops > 32)
        return true;

    *handled = true;
    if (!cg_expr(g, operand, held))
        return false;
    if (k == 0) {
        /* f() * 0 仍必须先调用 f 一次。 */
        cg_emit(g, 2, "    xorq %%rax, %%rax");
        return !g->failed;
    }
    if (k != high)
        cg_emit(g, 2, "    rrmovq %%rax, %%r10");
    for (uint64_t bit = high / 2; bit; bit /= 2) {
        cg_emit(g, 2, "    addq %%rax, %%rax");
        if (k & bit)
            cg_emit(g, 2, "    addq %%r10, %%rax");
    }
    if (negative) {
        cg_emit(g, 2, "    xorq %%rcx, %%rcx");
        cg_emit(g, 2, "    subq %%rax, %%rcx");
        cg_emit(g, 2, "    rrmovq %%rcx, %%rax");
    }
    return !g->failed;
}

/* 首次跳过循环体，先判断条件。此后每轮自然执行到尾部的条件判断。 */
bool cg_bottom_loop(Backend *g, const Ast *loop)
{
    unsigned body = cg_label(g), test = cg_label(g);
    cg_emit(g, 9, "    jmp L%u", test);
    cg_mark(g, body);
    if (!cg_stmt(g, loop->while_stmt.body))
        return false;
    cg_mark(g, test);
    return cg_branch(g, loop->while_stmt.cond, 0, true, body);
}

/* 紧跟比较用的 subq。irmovq 不修改条件码，所以 cmov 仍可读取比较结果。 */
void cg_cmov(Backend *g, const char *condition)
{
    cg_emit(g, 10, "    irmovq $0, %%rax");
    cg_emit(g, 10, "    irmovq $1, %%r10");
    cg_emit(g, 2, "    cmov%s %%r10, %%rax", condition);
}
