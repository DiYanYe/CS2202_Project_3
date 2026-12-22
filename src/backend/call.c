#include "internal.h"

#include <string.h>

static const char *const arg_regs[REG_ARGS] = {"%rdi", "%rsi", "%rdx", "%rcx"};

bool cg_function(Backend *g, const Ast *fn, size_t *stack_bytes)
{
    const Ast *body = fn->func.body;
    size_t n = fn->func.param_count;
    if (!body || body->kind != AST_BLOCK || !body->list.count || !body->list.items ||
        !body->list.items[body->list.count - 1] ||
        body->list.items[body->list.count - 1]->kind != AST_RETURN)
        return cg_error(g, fn, "函数末尾缺少 return");
    if (n > MAX_WORDS || (n && !fn->func.params))
        return cg_error(g, fn, "形参列表无效或过长");

    size_t globals = g->count;
    size_t copies = n < REG_ARGS ? n : REG_ARGS;
    for (size_t i = 0; i < n; ++i) {
        const Ast *p = fn->func.params[i];
        if (!p || p->kind != AST_PARAM || p->param.position != i + 1)
            return cg_error(g, fn, "形参应按从 1 开始的序号排列");
        /* 栈参数可以原地读写。跳过旧 %rbp 和返回地址后就是第 5 个参数。 */
        int pos = i < REG_ARGS ? -(int)((i + 1) * SLOT_BYTES)
                               : (int)((i - REG_ARGS + 2) * SLOT_BYTES);
        if (!cg_bind(g, p, p->param.id, pos, 0))
            return false;
    }

    g->slots = copies;
    g->exit_label = cg_label(g);
    size_t frame = 0;
    if (!cg_frame(g, fn, &frame))
        return false;

    if (strcmp(fn->func.name, "main") == 0)
        cg_emit(g, 0, "\nmain:");
    else
        cg_emit(g, 0, "\nF%s:", fn->func.name);

    /* 只用调用者保存寄存器做运算。被调用者保存寄存器中只改动 %rbp。 */
    cg_emit(g, 2, "    pushq %%rbp");
    cg_emit(g, 2, "    rrmovq %%rsp, %%rbp");
    if (frame) {
        cg_emit(g, 10, "    irmovq $%zu, %%r10", frame);
        cg_emit(g, 2, "    subq %%r10, %%rsp");
    }
    for (size_t i = 0; i < copies; ++i)
        cg_emit(g, 10, "    rmmovq %s, -%zu(%%rbp)", arg_regs[i], (i + 1) * SLOT_BYTES);

    if (!cg_stmt(g, body))
        return false;
    cg_mark(g, g->exit_label);
    cg_emit(g, 2, "    rrmovq %%rbp, %%rsp");
    cg_emit(g, 2, "    popq %%rbp");
    cg_emit(g, 1, "    ret");

    /* 调用链从 main 起算。超过内存的路径只需记成超限，避免逐层相加溢出。 */
    size_t total = 2 * SLOT_BYTES + frame + g->child_bytes;
    *stack_bytes = total > Y86_MEMORY ? Y86_MEMORY + 1 : total;
    g->count = globals;
    return !g->failed;
}

bool cg_call(Backend *g, const Ast *call, size_t held)
{
    const Symbol *callee = cg_find(g, call, call->call.id);
    if (!callee)
        return false;
    const Ast *fn = callee->decl;
    size_t n = call->call.arg_count;
    if (fn->kind != AST_FUNC || strcmp(fn->func.name, "main") == 0 ||
        n != fn->func.param_count || (n && !call->call.args))
        return cg_error(g, call, "调用目标或实参列表无效");
    if (held > MAX_WORDS || n > MAX_WORDS - held)
        return cg_error(g, call, "没有足够的空间保存实参");

    /* 先从左到右求值。f(g(), h()) 中 h 的调用不能冲掉 g 的结果。 */
    for (size_t i = 0; i < n; ++i) {
        if (!cg_expr(g, call->call.args[i], held + i))
            return false;
        cg_emit(g, 10, "    rmmovq %%rax, %d(%%rbp)", cg_temp(g, held + i));
    }

    /* 从最后一个参数压到第 5 个，再装入前四个参数寄存器。 */
    for (size_t i = n; i > REG_ARGS; --i) {
        cg_emit(g, 10, "    mrmovq %d(%%rbp), %%r10", cg_temp(g, held + i - 1));
        cg_emit(g, 2, "    pushq %%r10");
    }
    size_t copies = n < REG_ARGS ? n : REG_ARGS;
    for (size_t i = 0; i < copies; ++i)
        cg_emit(g, 10, "    mrmovq %d(%%rbp), %s", cg_temp(g, held + i), arg_regs[i]);

    size_t extra = (n - copies) * SLOT_BYTES;
    size_t peak = extra + callee->stack_bytes;
    if (peak > g->child_bytes)
        g->child_bytes = peak;
    cg_emit(g, 9, "    call F%s", fn->func.name);
    if (extra) {
        cg_emit(g, 10, "    irmovq $%zu, %%r10", extra);
        cg_emit(g, 2, "    addq %%r10, %%rsp");
    }
    return !g->failed;
}
