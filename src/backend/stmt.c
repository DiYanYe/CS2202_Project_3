#include "internal.h"

static bool assign(Backend *g, const Ast *n)
{
    const Ast *lhs = n->assign.lhs, *rhs = n->assign.rhs;
    if (!lhs || (lhs->kind != AST_VAR && lhs->kind != AST_ARRAY_REF))
        return cg_error(g, n, "赋值目标必须是变量或数组元素");

    if (lhs->kind == AST_ARRAY_REF) {
        /* buf[i] = next() 先确定元素地址，next 改动 i 也不会影响此次写入。 */
        int disp;
        if (!cg_array_address(g, lhs, 0, &disp))
            return false;
        int addr = cg_temp(g, 0);
        cg_emit(g, 10, "    rmmovq %%rax, %d(%%rbp)", addr);
        if (!cg_expr(g, rhs, 1))
            return false;
        cg_emit(g, 10, "    mrmovq %d(%%rbp), %%r10", addr);
        cg_emit(g, 10, "    rmmovq %%rax, %d(%%r10)", disp);
    } else {
        const Symbol *s = cg_scalar(g, lhs);
        if (!s || !cg_expr(g, rhs, 0))
            return false;
        if (s->offset) {
            cg_emit(g, 10, "    rmmovq %%rax, %d(%%rbp)", s->offset);
        } else {
            cg_emit(g, 10, "    irmovq G%s, %%r10", s->decl->decl.name);
            cg_emit(g, 10, "    rmmovq %%rax, 0(%%r10)");
        }
    }
    return !g->failed;
}

static bool if_statement(Backend *g, const Ast *n)
{
    unsigned no = cg_label(g);
    if (!cg_branch(g, n->if_stmt.cond, 0, false, no) ||
        !cg_stmt(g, n->if_stmt.then_branch))
        return false;
    if (n->if_stmt.else_branch) {
        unsigned end = cg_label(g);
        cg_emit(g, 9, "    jmp L%u", end);
        cg_mark(g, no);
        if (!cg_stmt(g, n->if_stmt.else_branch))
            return false;
        cg_mark(g, end);
    } else {
        cg_mark(g, no);
    }
    return !g->failed;
}

bool cg_stmt(Backend *g, const Ast *n)
{
    if (!n || g->failed)
        return cg_error(g, n, "缺少语句");
    switch (n->kind) {
    case AST_BLOCK: {
        if (n->list.count && !n->list.items)
            return cg_error(g, n, "语句列表为空指针");
        size_t outer = g->count;
        for (size_t i = 0; i < n->list.count; ++i)
            if (!cg_stmt(g, n->list.items[i]))
                return false;
        g->count = outer;
        return true;
    }
    case AST_DECL: {
        if (n->decl.is_global || !n->decl.init)
            return cg_error(g, n, "局部声明必须给出初值");
        if (g->slots >= MAX_WORDS)
            return cg_error(g, n, "局部变量过多");
        if (!cg_expr(g, n->decl.init, 0))
            return false;
        int offset = -(int)(++g->slots * SLOT_BYTES);
        if (!cg_bind(g, n, n->decl.id, offset, 0))
            return false;
        cg_emit(g, 10, "    rmmovq %%rax, %d(%%rbp)", offset);
        break;
    }
    case AST_ASSIGN:
        return assign(g, n);
    case AST_IF:
        return if_statement(g, n);
    case AST_WHILE: {
        if (g->opts.opt_loop)
            return cg_bottom_loop(g, n);
        unsigned test = cg_label(g), end = cg_label(g);
        cg_mark(g, test);
        if (!cg_branch(g, n->while_stmt.cond, 0, false, end) ||
            !cg_stmt(g, n->while_stmt.body))
            return false;
        cg_emit(g, 9, "    jmp L%u", test);
        cg_mark(g, end);
        break;
    }
    case AST_CALL:
        return cg_call(g, n, 0);  /* 保留调用产生的副作用，忽略返回值 */
    case AST_RETURN:
        if (!cg_expr(g, n->value, 0))
            return false;
        cg_emit(g, 9, "    jmp L%u", g->exit_label);
        break;
    default:
        return cg_error(g, n, "这里需要声明或语句");
    }
    return !g->failed;
}
