#include "internal.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

/* 只有当前作用域可见的符号留在表里。离开块时恢复 count，槽号仍按声明顺序递增。 */
static const Symbol *lookup(const Backend *g, unsigned id)
{
    for (size_t i = g->count; i > 0; --i)
        if (g->symbols[i - 1].id == id)
            return &g->symbols[i - 1];
    return NULL;
}

const Symbol *cg_find(Backend *g, const Ast *n, unsigned id)
{
    const Symbol *s = lookup(g, id);
    if (!s)
        cg_error(g, n, "找不到可见的声明");
    return s;
}

bool cg_bind(Backend *g, const Ast *n, unsigned id, int offset, size_t stack_bytes)
{
    if (!id || lookup(g, id))
        return cg_error(g, n, "声明编号无效或重复");
    if (g->count == g->capacity) {
        if (g->capacity > SIZE_MAX / sizeof(Symbol) / 2)
            return cg_error(g, n, "符号表过大");
        size_t cap = g->capacity ? g->capacity * 2 : 32;
        Symbol *symbols = realloc(g->symbols, cap * sizeof(Symbol));
        if (!symbols)
            return cg_error(g, n, "无法分配符号表");
        g->symbols = symbols;
        g->capacity = cap;
    }
    g->symbols[g->count++] = (Symbol){id, n, offset, stack_bytes};
    return true;
}

/* 临时值放在所有局部变量之后。算右子树时，不能覆盖外层保存的左操作数。 */
int cg_temp(Backend *g, size_t held)
{
    if (held >= MAX_WORDS - g->temp_base) {
        cg_error(g, NULL, "表达式需要的临时槽过多");
        return 0;
    }
    if (held + 1 > g->temps)
        g->temps = held + 1;
    return -(int)((g->temp_base + held + 1) * SLOT_BYTES);
}

/* 预走同一套翻译逻辑，cg_emit 暂不写文件。这样各优化模式只为实际用到的临时值留槽。 */
bool cg_frame(Backend *g, const Ast *fn, size_t *frame)
{
    size_t params = g->slots;
    g->temps = g->temp_base = g->child_bytes = 0;
    g->planning = true;
    bool ok = cg_stmt(g, fn->func.body);
    g->planning = false;
    if (!ok || g->failed)
        return false;

    g->temp_base = g->slots;
    g->slots = params;
    if (g->temps > MAX_WORDS - g->temp_base)
        return cg_error(g, fn, "固定栈帧超出内存");
    *frame = SLOT_BYTES * (g->temp_base + g->temps);
    return true;
}

/* 先生成函数，再按源文件中的声明顺序写全局数据。 */
static bool data_section(Backend *g, const Ast *program)
{
    bool aligned = false;
    for (size_t i = 0; i < program->list.count; ++i) {
        const Ast *n = program->list.items[i];
        if (n->kind == AST_FUNC)
            continue;
        if (!aligned) {
            cg_emit(g, (SLOT_BYTES - g->pc % SLOT_BYTES) % SLOT_BYTES, "\n.align 8");
            aligned = true;
        }
        if (n->kind == AST_DECL) {
            const Ast *init = n->decl.init;
            if (init && init->kind != AST_NUM)
                return cg_error(g, n, "全局初值应由前端算成常量");
            cg_emit(g, 0, "G%s:", n->decl.name);
            cg_emit(g, SLOT_BYTES, "    .quad 0x%" PRIx64, init ? (uint64_t)init->number : UINT64_C(0));
        } else {
            size_t length = n->array_decl.length;
            if (!length || length > (Y86_MEMORY - g->pc) / SLOT_BYTES || n->array_decl.init)
                return cg_error(g, n, "全局数组长度超出内存或初值不为零");
            cg_emit(g, 0, "G%s:", n->array_decl.name);
            for (size_t j = 0; j < length; ++j)
                cg_emit(g, SLOT_BYTES, "    .quad 0");
        }
        if (g->failed)
            return false;
    }
    return true;
}

static bool valid_name(const char *name)
{
    if (!name || !*name || (*name >= '0' && *name <= '9'))
        return false;
    return name[strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")] == '\0';
}

bool cg_layout_program(Backend *g, const Ast *program)
{
    size_t main_stack = 0;
    for (size_t i = 0; i < program->list.count; ++i) {
        const Ast *n = program->list.items[i];
        if (!n)
            return cg_error(g, program, "缺少顶层声明");
        if (n->kind == AST_FUNC) {
            if (!valid_name(n->func.name))
                return cg_error(g, n, "函数名称无效");
            bool main_fn = strcmp(n->func.name, "main") == 0;
            if (main_fn && (main_stack || n->func.param_count))
                return cg_error(g, n, "要求唯一的无参 main");

            /* 先定义再调用，生成完才登记函数，后面的调用可直接复用它的栈峰值。 */
            size_t stack = 0;
            if (!cg_function(g, n, &stack) || !cg_bind(g, n, n->func.id, 0, stack))
                return false;
            if (main_fn)
                main_stack = stack;
        } else if (n->kind == AST_DECL && n->decl.is_global && valid_name(n->decl.name)) {
            if (!cg_bind(g, n, n->decl.id, 0, 0))
                return false;
        } else if (n->kind == AST_ARRAY_DECL && valid_name(n->array_decl.name)) {
            if (!cg_bind(g, n, n->array_decl.id, 0, 0))
                return false;
        } else {
            return cg_error(g, n, "顶层只允许函数、全局标量和一维数组");
        }
    }
    if (!main_stack)
        return cg_error(g, program, "缺少 main");
    if (!data_section(g, program))
        return false;
    if (main_stack > Y86_MEMORY - g->pc)
        return cg_error(g, program, "代码、全局数据与最大栈用量合计超过 8192 字节");
    return !g->failed;
}
