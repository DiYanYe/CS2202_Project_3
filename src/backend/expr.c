#include "internal.h"

#include <inttypes.h>

/* 每次 32 位运算后把低 32 位转为带符号的 64 位值。
 * (低 32 位 XOR 0x80000000) - 0x80000000 可同时处理正数和负数。 */
static void sign_extend32(Backend *g)
{
    cg_emit(g, 10, "    irmovq $0xffffffff, %%r10");
    cg_emit(g, 2,  "    andq %%r10, %%rax");
    cg_emit(g, 10, "    irmovq $0x80000000, %%r10");
    cg_emit(g, 2,  "    xorq %%r10, %%rax");
    cg_emit(g, 2,  "    subq %%r10, %%rax");
}

const Symbol *cg_scalar(Backend *g, const Ast *n)
{
    const Symbol *s = cg_find(g, n, n->id);
    if (s && (s->decl->kind == AST_PARAM || s->decl->kind == AST_DECL))
        return s;
    cg_error(g, n, "此处需要标量变量或形参");
    return NULL;
}

/* 返回地址为 %rax + displacement。常量下标直接用访存指令的位移字段。 */
bool cg_array_address(Backend *g, const Ast *n, size_t held, int *displacement)
{
    const Symbol *s = cg_find(g, n, n->array_ref.id);
    const Ast *index = n->array_ref.index;
    if (!s || s->decl->kind != AST_ARRAY_DECL || !index)
        return cg_error(g, n, "数组或下标无效");
    const Ast *array = s->decl;
    if (index->kind == AST_NUM) {
        if (index->number < 0 || (uint64_t)index->number >= array->array_decl.length ||
            index->number >= MAX_WORDS)
            return cg_error(g, index, "常量下标超出数组或内存范围");
        *displacement = (int)index->number * SLOT_BYTES;
        cg_emit(g, 10, "    irmovq G%s, %%rax", array->array_decl.name);
    } else {
        if (!cg_expr(g, index, held))
            return false;
        *displacement = 0;
        for (int i = 0; i < 3; ++i)
            cg_emit(g, 2, "    addq %%rax, %%rax");
        cg_emit(g, 10, "    irmovq G%s, %%r10", array->array_decl.name);
        cg_emit(g, 2, "    addq %%r10, %%rax");
    }
    return !g->failed;
}

/* 左操作数暂存在当前帧中，右子树即使调用函数也不会破坏它。
 * 回来时 %rax 是左操作数，%rcx 是右操作数，减法和比较都用这个顺序。 */
static bool operands(Backend *g, const Ast *n, size_t held)
{
    int tmp = cg_temp(g, held);
    if (!tmp || !cg_expr(g, n->binary.left, held))
        return false;
    cg_emit(g, 10, "    rmmovq %%rax, %d(%%rbp)", tmp);
    if (!cg_expr(g, n->binary.right, held + 1))
        return false;
    cg_emit(g, 2, "    rrmovq %%rax, %%rcx");
    cg_emit(g, 10, "    mrmovq %d(%%rbp), %%rax", tmp);
    return !g->failed;
}

static const char *condition(AstOp op, bool positive)
{
    switch (op) {
    case AST_OP_LT: return positive ? "l" : "ge";
    case AST_OP_LE: return positive ? "le" : "g";
    case AST_OP_GT: return positive ? "g" : "le";
    case AST_OP_GE: return positive ? "ge" : "l";
    case AST_OP_EQ: return positive ? "e" : "ne";
    case AST_OP_NE: return positive ? "ne" : "e";
    default: return NULL;
    }
}

/* 条件上下文可以直接跳转，无需先把比较结果写成 0 或 1。 */
bool cg_branch(Backend *g, const Ast *n, size_t held, bool on_true, unsigned target)
{
    if (!n || g->failed)
        return cg_error(g, n, "缺少条件表达式");
    if (n->kind == AST_UNARY && n->unary.op == AST_OP_NOT)
        return cg_branch(g, n->unary.operand, held, !on_true, target);
    if (n->kind == AST_BINOP) {
        AstOp op = n->binary.op;
        if (op == AST_OP_AND || op == AST_OP_OR) {
            /* a && b 遇假短路，a || b 遇真短路。短路时跳到目标或跳过右侧。 */
            bool stop_on = op == AST_OP_OR;
            unsigned stop = stop_on == on_true ? target : cg_label(g);
            if (!cg_branch(g, n->binary.left, held, stop_on, stop) ||
                !cg_branch(g, n->binary.right, held, on_true, target))
                return false;
            if (stop_on != on_true)
                cg_mark(g, stop);
            return !g->failed;
        }
        const char *cc = condition(op, on_true);
        if (cc) {
            if (!operands(g, n, held))
                return false;
            cg_emit(g, 2, "    subq %%rcx, %%rax");
            cg_emit(g, 9, "    j%s L%u", cc, target);
            return !g->failed;
        }
    }
    if (!cg_expr(g, n, held))
        return false;
    cg_emit(g, 2, "    andq %%rax, %%rax");
    cg_emit(g, 9, "    j%s L%u", on_true ? "ne" : "e", target);
    return !g->failed;
}

static bool boolean_value(Backend *g, const Ast *n, size_t held)
{
    unsigned yes = cg_label(g), end = cg_label(g);
    if (!cg_branch(g, n, held, true, yes))
        return false;
    cg_emit(g, 10, "    irmovq $0, %%rax");
    cg_emit(g, 9, "    jmp L%u", end);
    cg_mark(g, yes);
    cg_emit(g, 10, "    irmovq $1, %%rax");
    cg_mark(g, end);
    return !g->failed;
}

/* Y86-64 没有乘法和移位指令。掩码与被乘数每轮一起翻倍，
 * 乘数对应位为 1 才累加。取结果低 w 位时，补码负数同样适用。 */
static void multiply(Backend *g, unsigned width)
{
    unsigned loop = cg_label(g), skip = cg_label(g);
    cg_emit(g, 2, "    xorq %%r8, %%r8");          /* 累加器 */
    cg_emit(g, 10, "    irmovq $1, %%r9");         /* 掩码 */
    cg_emit(g, 10, "    irmovq $%u, %%r10", width);
    cg_emit(g, 10, "    irmovq $1, %%r11");
    cg_mark(g, loop);
    cg_emit(g, 2, "    rrmovq %%rcx, %%rdx");
    cg_emit(g, 2, "    andq %%r9, %%rdx");
    cg_emit(g, 9, "    je L%u", skip);
    cg_emit(g, 2, "    addq %%rax, %%r8");
    cg_mark(g, skip);
    cg_emit(g, 2, "    addq %%rax, %%rax");
    cg_emit(g, 2, "    addq %%r9, %%r9");
    cg_emit(g, 2, "    subq %%r11, %%r10");
    cg_emit(g, 9, "    jne L%u", loop);
    cg_emit(g, 2, "    rrmovq %%r8, %%rax");
}

static bool binary_expr(Backend *g, const Ast *n, size_t held)
{
    AstOp op = n->binary.op;
    const Ast *a = n->binary.left, *b = n->binary.right;
    if (!a || !b)
        return cg_error(g, n, "缺少二元运算的操作数");
    if (op == AST_OP_AND || op == AST_OP_OR)
        return boolean_value(g, n, held);
    const char *cc = condition(op, true);
    if (cc) {
        if (!g->opts.opt_cmov)
            return boolean_value(g, n, held);
        if (!operands(g, n, held))
            return false;
        cg_emit(g, 2, "    subq %%rcx, %%rax");
        cg_cmov(g, cc);
        return !g->failed;
    }

    unsigned width = a->bits > b->bits ? a->bits : b->bits;
    if (n->bits != width || n->calc_bits != width)
        return cg_error(g, n, "算术或位运算的位宽不匹配");
    if (op == AST_OP_MUL && g->opts.opt_mul) {
        bool handled;
        if (!cg_constant_mul(g, n, held, &handled))
            return false;
        if (handled)
            return true;
    }

    if (!operands(g, n, held))
        return false;
    switch (op) {
    case AST_OP_ADD: cg_emit(g, 2, "    addq %%rcx, %%rax"); break;
    case AST_OP_SUB: cg_emit(g, 2, "    subq %%rcx, %%rax"); break;
    case AST_OP_MUL: multiply(g, width); break;
    case AST_OP_BIT_AND: cg_emit(g, 2, "    andq %%rcx, %%rax"); break;
    case AST_OP_BIT_XOR: cg_emit(g, 2, "    xorq %%rcx, %%rax"); break;
    case AST_OP_BIT_OR:
        /* (a XOR b) XOR (a AND b) */
        cg_emit(g, 2, "    rrmovq %%rax, %%r10");
        cg_emit(g, 2, "    andq %%rcx, %%r10");
        cg_emit(g, 2, "    xorq %%rcx, %%rax");
        cg_emit(g, 2, "    xorq %%r10, %%rax");
        break;
    default: return cg_error(g, n, "未知的二元运算符");
    }
    return !g->failed;
}

bool cg_expr(Backend *g, const Ast *n, size_t held)
{
    if (!n || g->failed || (n->bits != 32 && n->bits != 64))
        return cg_error(g, n, "需要有效的 32 或 64 位表达式");
    switch (n->kind) {
    case AST_NUM:
        if (n->bits == 32 && (n->number < INT32_MIN || n->number > INT32_MAX))
            return cg_error(g, n, "数字超出 32 位范围");
        cg_emit(g, 10, "    irmovq $0x%" PRIx64 ", %%rax", (uint64_t)n->number);
        return !g->failed;
    case AST_VAR: {
        const Symbol *s = cg_scalar(g, n);
        if (!s)
            return false;
        if (s->offset) {
            cg_emit(g, 10, "    mrmovq %d(%%rbp), %%rax", s->offset);
        } else {
            cg_emit(g, 10, "    irmovq G%s, %%r10", s->decl->decl.name);
            cg_emit(g, 10, "    mrmovq 0(%%r10), %%rax");
        }
        return !g->failed;
    }
    case AST_ARRAY_REF: {
        int disp;
        if (!cg_array_address(g, n, held, &disp))
            return false;
        cg_emit(g, 10, "    mrmovq %d(%%rax), %%rax", disp);
        return !g->failed;
    }
    case AST_CALL:
        return cg_call(g, n, held);
    case AST_UNARY:
        if (n->unary.op == AST_OP_NOT)
            return boolean_value(g, n, held);
        if (!cg_expr(g, n->unary.operand, held))
            return false;
        switch (n->unary.op) {
        case AST_OP_ADD: return true;
        case AST_OP_SUB:
            cg_emit(g, 2, "    xorq %%rcx, %%rcx");
            cg_emit(g, 2, "    subq %%rax, %%rcx");
            cg_emit(g, 2, "    rrmovq %%rcx, %%rax");
            break;
        case AST_OP_BIT_NOT:
            cg_emit(g, 10, "    irmovq $-1, %%r10");
            cg_emit(g, 2, "    xorq %%r10, %%rax");
            break;
        default: return cg_error(g, n, "未知的一元运算符");
        }
        break;
    case AST_BINOP:
        if (!binary_expr(g, n, held))
            return false;
        if (condition(n->binary.op, true) || n->binary.op == AST_OP_AND || n->binary.op == AST_OP_OR)
            return true;   /* 0 和 1 已经是有效的 64 位值 */
        break;
    default:
        return cg_error(g, n, "需要表达式");
    }
    if (n->bits == 32)
        sign_extend32(g);
    return !g->failed;
}
