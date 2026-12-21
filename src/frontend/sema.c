#include "internal.h"

/* 按 MiniC 位宽折叠，遇到运行时表达式返回 false。 */
static int64_t sext32(uint32_t u)
{
    return (int64_t)(u & 0x7fffffffu) - (int64_t)(u & 0x80000000u);
}

static int64_t fit_bits(int64_t v, unsigned bits)
{
    if (bits == 32)
        return sext32((uint32_t)v);
    return v;
}

static int64_t wrap_add(int64_t a, int64_t b, unsigned bits)
{
    if (bits == 32)
        return sext32((uint32_t)a + (uint32_t)b);
    return (int64_t)((uint64_t)a + (uint64_t)b);
}

static int64_t wrap_sub(int64_t a, int64_t b, unsigned bits)
{
    if (bits == 32)
        return sext32((uint32_t)a - (uint32_t)b);
    return (int64_t)((uint64_t)a - (uint64_t)b);
}

static int64_t wrap_mul(int64_t a, int64_t b, unsigned bits)
{
    if (bits == 32)
        return sext32((uint32_t)a * (uint32_t)b);
    return (int64_t)((uint64_t)a * (uint64_t)b);
}

static int64_t wrap_neg(int64_t a, unsigned bits)
{
    if (bits == 32)
        return sext32(0u - (uint32_t)a);
    return (int64_t)(0ull - (uint64_t)a);
}

bool fold_const(const Ast *e, int64_t *out)
{
    switch (e->kind) {
    case AST_NUM:
        *out = fit_bits(e->number, e->bits ? e->bits : 64u);
        return true;

    case AST_UNARY: {
        int64_t v = 0;
        if (!fold_const(e->unary.operand, &v))
            return false;
        unsigned bits = e->calc_bits ? e->calc_bits : 64u;
        switch (e->unary.op) {
        case AST_OP_ADD:     *out = v; return true;
        case AST_OP_SUB:     *out = wrap_neg(v, bits); return true;
        case AST_OP_BIT_NOT: *out = fit_bits((int64_t)~(uint64_t)v, bits); return true;
        case AST_OP_NOT:     *out = (v == 0) ? 1 : 0; return true;
        default: break;
        }
        break;
    }

    case AST_BINOP: {
        int64_t a = 0, b = 0;
        if (!fold_const(e->binary.left, &a))
            return false;
        if (!fold_const(e->binary.right, &b))
            return false;
        unsigned bits = e->calc_bits;
        switch (e->binary.op) {
        case AST_OP_ADD:     *out = wrap_add(a, b, bits); return true;
        case AST_OP_SUB:     *out = wrap_sub(a, b, bits); return true;
        case AST_OP_MUL:     *out = wrap_mul(a, b, bits); return true;
        case AST_OP_BIT_AND: *out = fit_bits(a & b, bits); return true;
        case AST_OP_BIT_OR:  *out = fit_bits(a | b, bits); return true;
        case AST_OP_BIT_XOR: *out = fit_bits(a ^ b, bits); return true;
        case AST_OP_LT:      *out = (a < b) ? 1 : 0; return true;
        case AST_OP_LE:      *out = (a <= b) ? 1 : 0; return true;
        case AST_OP_GT:      *out = (a > b) ? 1 : 0; return true;
        case AST_OP_GE:      *out = (a >= b) ? 1 : 0; return true;
        case AST_OP_EQ:      *out = (a == b) ? 1 : 0; return true;
        case AST_OP_NE:      *out = (a != b) ? 1 : 0; return true;
        case AST_OP_AND:     *out = (a != 0 && b != 0) ? 1 : 0; return true;
        case AST_OP_OR:      *out = (a != 0 || b != 0) ? 1 : 0; return true;
        default: break;
        }
        break;
    }

    default:
        break;
    }

    return false;
}
