/* parser.c — MiniC 递归下降语法分析 + 语义检查
 *
 * 覆盖 spec.md 第 1 节（语言规格）与 3.2/3.3（AST 与名字解析）。
 * 基于 lexer.h 产出的 token 数组；边解析边建 AST、填 id / bits / calc_bits。
 * 出错即停：向 stderr 报 "文件名:行:列: 原因"，返回 NULL。
 */
#include "internal.h"
#include "symtab.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* 内存：AST arena                                                     */
/* ------------------------------------------------------------------ */

typedef struct ArenaBlock {
    struct ArenaBlock *next;
    size_t used, cap;
    unsigned char data[];  /* 柔性数组，按 8 字节对齐分配 */
} ArenaBlock;

struct AstArena {
    Ast root; /* 首成员，ast_free 可从根指针恢复整个 arena */
    ArenaBlock *head;
};

static void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) {
        fprintf(stderr, "内存不足\n");
        exit(1);
    }
    return p;
}

static AstArena *arena_new(void)
{
    AstArena *a = xmalloc(sizeof *a);
    *a = (AstArena){0};
    return a;
}

void ast_free(Ast *program)
{
    AstArena *arena = (AstArena *)program;
    if (!arena)
        return;
    ArenaBlock *b = arena->head;
    while (b) {
        ArenaBlock *next = b->next;
        free(b);
        b = next;
    }
    free(arena);
}

static void *arena_alloc(AstArena *a, size_t size)
{
    size = (size + 7u) & ~(size_t)7u;
    if (size == 0)
        size = 8;

    ArenaBlock *b = a->head;
    if (!b || b->used + size > b->cap) {
        size_t cap = 16u * 1024u;
        if (size > cap)
            cap = size;
        b = xmalloc(sizeof(ArenaBlock) + cap);
        b->next = a->head;
        b->used = 0;
        b->cap = cap;
        a->head = b;
    }
    void *p = b->data + b->used;
    b->used += size;
    memset(p, 0, size);
    return p;
}

static char *arena_strndup(AstArena *a, const char *s, size_t len)
{
    char *r = arena_alloc(a, len + 1);
    memcpy(r, s, len);
    r[len] = '\0';
    return r;
}

/* 追加式链表（节点都从 arena 分配，不需要单独 free） */
typedef struct ListCell {
    const Ast *item;
    struct ListCell *next;
} ListCell;

typedef struct {
    ListCell *head;
    ListCell *tail;
    size_t count;
} NodeList;

static void nl_push(AstArena *a, NodeList *l, const Ast *n)
{
    ListCell *c = arena_alloc(a, sizeof *c);
    c->item = n;
    c->next = NULL;
    if (l->tail)
        l->tail->next = c;
    else
        l->head = c;
    l->tail = c;
    l->count++;
}

static const Ast *const *nl_freeze(AstArena *a, NodeList *l, size_t *count_out)
{
    *count_out = l->count;
    if (l->count == 0)
        return NULL;
    const Ast **arr = arena_alloc(a, l->count * sizeof *arr);
    size_t i = 0;
    for (ListCell *c = l->head; c; c = c->next)
        arr[i++] = c->item;
    return arr;
}

/* ------------------------------------------------------------------ */
/* 解析器状态                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    const TokenList *toks;
    size_t pos;
    const char *filename;
    AstArena *arena;
    Symtab *sym;

    unsigned next_id;       /* 下一个可用的声明 id（全编译单元唯一） */
    const char *cur_func;   /* 当前正在解析的函数名（用于“不支持递归”提示） */
    unsigned local_count;   /* 当前函数内已出现的局部声明数 */
    int const_init;         /* >0：正在解析全局初值，禁止读变量/调用函数 */
    bool failed;
} Parser;

static void perr(Parser *p, unsigned line, unsigned col, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    diag_error(p->filename, line, col, "%s", buf);
    p->failed = true;
}

/* ------------------------------------------------------------------ */
/* token 访问                                                          */
/* ------------------------------------------------------------------ */

static const Token *cur(Parser *p)
{
    return &p->toks->data[p->pos];
}

static const Token *adv(Parser *p)
{
    const Token *t = cur(p);
    if (t->kind != TK_EOF)
        p->pos++;
    return t;
}

static bool at(Parser *p, TokKind k)
{
    return cur(p)->kind == k;
}

static bool accept(Parser *p, TokKind k)
{
    if (at(p, k)) {
        adv(p);
        return true;
    }
    return false;
}

static void describe_token(const Token *t, char *buf, size_t n)
{
    if (t->kind == TK_EOF)
        snprintf(buf, n, "文件结尾");
    else
        snprintf(buf, n, "%s \"%.*s\"", token_kind_name(t->kind), (int)t->len, t->lexeme);
}

static const Token *expect(Parser *p, TokKind k, const char *what)
{
    if (at(p, k))
        return adv(p);
    const Token *t = cur(p);
    char desc[128];
    describe_token(t, desc, sizeof desc);
    perr(p, t->line, t->col, "期望 %s，但遇到 %s", what, desc);
    return NULL;
}

static bool tok_eq(const Token *t, const char *s)
{
    return strlen(s) == t->len && memcmp(t->lexeme, s, t->len) == 0;
}

/* ------------------------------------------------------------------ */
/* AST 节点构造                                                        */
/* ------------------------------------------------------------------ */

static Ast *new_ast_at(Parser *p, AstKind kind, unsigned line, unsigned col)
{
    Ast *n = arena_alloc(p->arena, sizeof *n);
    n->kind = kind;
    n->line = line;
    n->column = col;
    return n;
}

static Ast *new_ast(Parser *p, AstKind kind, const Token *t)
{
    return new_ast_at(p, kind, t->line, t->col);
}

static Ast *make_binop(Parser *p, AstOp op, const Token *op_tok, Ast *l, Ast *r)
{
    Ast *n = new_ast(p, AST_BINOP, op_tok);
    n->binary.op = op;
    n->binary.left = l;
    n->binary.right = r;
    unsigned w = (l->bits > r->bits) ? l->bits : r->bits;
    n->calc_bits = w;
    switch (op) {
    case AST_OP_LT: case AST_OP_LE: case AST_OP_GT: case AST_OP_GE:
    case AST_OP_EQ: case AST_OP_NE: case AST_OP_AND: case AST_OP_OR:
        n->bits = 32u; /* 比较与逻辑运算的结果是 0/1，按 i32 处理 */
        break;
    default:
        n->bits = w;
        break;
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* 前向声明                                                            */
/* ------------------------------------------------------------------ */

static Ast *parse_expression(Parser *p);
static Ast *parse_statement(Parser *p);
static Ast *parse_block_braced(Parser *p, bool new_scope);
static Ast *parse_local_decl(Parser *p);
static Ast *parse_call_after_name(Parser *p, const Token *name_tok);
static Ast *parse_array_ref_after_name(Parser *p, const Token *name_tok);

/* ------------------------------------------------------------------ */
/* 表达式：按优先级从低到高逐层递归                                     */
/*   ||  ->  &&  ->  |  ->  ^  ->  &  ->  ==/!=  ->  < <= > >=          */
/*   ->  + -  ->  *  ->  一元  ->  primary                              */
/* ------------------------------------------------------------------ */

static Ast *parse_primary(Parser *p)
{
    const Token *t = cur(p);

    switch (t->kind) {
    case TK_INT_CONST: {
        adv(p);
        Ast *n = new_ast(p, AST_NUM, t);
        n->number = t->value;
        n->bits = t->bits;
        return n;
    }

    case TK_IDENT: {
        if (p->const_init > 0) {
            perr(p, t->line, t->col,
                 "全局变量的初值必须是常量表达式，不能引用名字 %.*s",
                 (int)t->len, t->lexeme);
            return NULL;
        }
        adv(p);
        if (at(p, TK_LPAREN))
            return parse_call_after_name(p, t);
        if (at(p, TK_LBRACK))
            return parse_array_ref_after_name(p, t);

        /* 普通变量引用 */
        Symbol *sym = symtab_lookup(p->sym, t->lexeme, t->len);
        if (!sym) {
            perr(p, t->line, t->col, "未声明的变量 %.*s", (int)t->len, t->lexeme);
            return NULL;
        }
        if (sym->initializing) {
            perr(p, t->line, t->col, "变量 %.*s 在初始化时不能引用自己",
                 (int)t->len, t->lexeme);
            return NULL;
        }
        if (sym->kind == SYM_FUNC) {
            perr(p, t->line, t->col, "函数 %.*s 不能当作变量使用",
                 (int)t->len, t->lexeme);
            return NULL;
        }
        if (sym->kind == SYM_ARRAY) {
            perr(p, t->line, t->col, "数组 %.*s 必须带下标使用",
                 (int)t->len, t->lexeme);
            return NULL;
        }
        Ast *n = new_ast(p, AST_VAR, t);
        n->id = sym->id;
        n->bits = 64;
        return n;
    }

    case TK_LPAREN: {
        adv(p);
        Ast *e = parse_expression(p);
        if (!e)
            return NULL;
        if (!expect(p, TK_RPAREN, "')'"))
            return NULL;
        return e;
    }

    default: {
        char desc[128];
        describe_token(t, desc, sizeof desc);
        perr(p, t->line, t->col, "表达式里出现意外的 %s", desc);
        return NULL;
    }
    }
}

static Ast *parse_unary(Parser *p)
{
    const Token *t = cur(p);
    if (t->kind == TK_PLUS || t->kind == TK_MINUS ||
        t->kind == TK_NOT || t->kind == TK_BITNOT) {
        adv(p);
        Ast *operand = parse_unary(p);
        if (!operand)
            return NULL;
        AstOp op;
        switch (t->kind) {
        case TK_PLUS:   op = AST_OP_ADD; break;
        case TK_MINUS:  op = AST_OP_SUB; break;
        case TK_NOT:    op = AST_OP_NOT; break;
        default:        op = AST_OP_BIT_NOT; break; /* TK_BITNOT */
        }
        Ast *n = new_ast(p, AST_UNARY, t);
        n->unary.op = op;
        n->unary.operand = operand;
        n->calc_bits = operand->bits;                     /* 取操作数位宽 */
        n->bits = (op == AST_OP_NOT) ? 32u : operand->bits; /* ! 结果 i32 */
        return n;
    }
    return parse_primary(p);
}

static Ast *parse_mul(Parser *p)
{
    Ast *l = parse_unary(p);
    if (!l)
        return NULL;
    while (at(p, TK_STAR)) {
        const Token *op = adv(p);
        Ast *r = parse_unary(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_MUL, op, l, r);
    }
    return l;
}

static Ast *parse_add(Parser *p)
{
    Ast *l = parse_mul(p);
    if (!l)
        return NULL;
    while (at(p, TK_PLUS) || at(p, TK_MINUS)) {
        const Token *op = adv(p);
        AstOp aop = (op->kind == TK_PLUS) ? AST_OP_ADD : AST_OP_SUB;
        Ast *r = parse_mul(p);
        if (!r)
            return NULL;
        l = make_binop(p, aop, op, l, r);
    }
    return l;
}

static Ast *parse_rel(Parser *p)
{
    Ast *l = parse_add(p);
    if (!l)
        return NULL;
    while (at(p, TK_LT) || at(p, TK_LE) || at(p, TK_GT) || at(p, TK_GE)) {
        const Token *op = adv(p);
        AstOp aop;
        switch (op->kind) {
        case TK_LT: aop = AST_OP_LT; break;
        case TK_LE: aop = AST_OP_LE; break;
        case TK_GT: aop = AST_OP_GT; break;
        default:    aop = AST_OP_GE; break;
        }
        Ast *r = parse_add(p);
        if (!r)
            return NULL;
        l = make_binop(p, aop, op, l, r);
    }
    return l;
}

static Ast *parse_eq(Parser *p)
{
    Ast *l = parse_rel(p);
    if (!l)
        return NULL;
    while (at(p, TK_EQ) || at(p, TK_NE)) {
        const Token *op = adv(p);
        AstOp aop = (op->kind == TK_EQ) ? AST_OP_EQ : AST_OP_NE;
        Ast *r = parse_rel(p);
        if (!r)
            return NULL;
        l = make_binop(p, aop, op, l, r);
    }
    return l;
}

static Ast *parse_bitand(Parser *p)
{
    Ast *l = parse_eq(p);
    if (!l)
        return NULL;
    while (at(p, TK_BITAND)) {
        const Token *op = adv(p);
        Ast *r = parse_eq(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_BIT_AND, op, l, r);
    }
    return l;
}

static Ast *parse_bitxor(Parser *p)
{
    Ast *l = parse_bitand(p);
    if (!l)
        return NULL;
    while (at(p, TK_BITXOR)) {
        const Token *op = adv(p);
        Ast *r = parse_bitand(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_BIT_XOR, op, l, r);
    }
    return l;
}

static Ast *parse_bitor(Parser *p)
{
    Ast *l = parse_bitxor(p);
    if (!l)
        return NULL;
    while (at(p, TK_BITOR)) {
        const Token *op = adv(p);
        Ast *r = parse_bitxor(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_BIT_OR, op, l, r);
    }
    return l;
}

static Ast *parse_and(Parser *p)
{
    Ast *l = parse_bitor(p);
    if (!l)
        return NULL;
    while (at(p, TK_AND)) {
        const Token *op = adv(p);
        Ast *r = parse_bitor(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_AND, op, l, r);
    }
    return l;
}

static Ast *parse_or(Parser *p)
{
    Ast *l = parse_and(p);
    if (!l)
        return NULL;
    while (at(p, TK_OR)) {
        const Token *op = adv(p);
        Ast *r = parse_and(p);
        if (!r)
            return NULL;
        l = make_binop(p, AST_OP_OR, op, l, r);
    }
    return l;
}

static Ast *parse_expression(Parser *p)
{
    return parse_or(p);
}

/* ------------------------------------------------------------------ */
/* 函数调用、数组下标                                                  */
/* ------------------------------------------------------------------ */

/* 当前 token 是 '('；name_tok 是函数名 */
static Ast *parse_call_after_name(Parser *p, const Token *name_tok)
{
    Symbol *sym = symtab_lookup(p->sym, name_tok->lexeme, name_tok->len);
    if (!sym) {
        if (p->cur_func && tok_eq(name_tok, p->cur_func)) {
            perr(p, name_tok->line, name_tok->col, "不支持递归调用 %.*s",
                 (int)name_tok->len, name_tok->lexeme);
        } else {
            perr(p, name_tok->line, name_tok->col,
                 "函数 %.*s 未定义（函数必须先定义后调用）",
                 (int)name_tok->len, name_tok->lexeme);
        }
        return NULL;
    }
    if (sym->kind != SYM_FUNC) {
        perr(p, name_tok->line, name_tok->col, "%.*s 不是函数，不能调用",
             (int)name_tok->len, name_tok->lexeme);
        return NULL;
    }
    if (strcmp(sym->name, "main") == 0) {
        perr(p, name_tok->line, name_tok->col, "main 只能由启动代码调用");
        return NULL;
    }

    adv(p); /* '(' */

    NodeList args = {0};
    if (!at(p, TK_RPAREN)) {
        for (;;) {
            Ast *a = parse_expression(p);
            if (!a)
                return NULL;
            nl_push(p->arena, &args, a);
            if (!accept(p, TK_COMMA))
                break;
        }
    }
    if (!expect(p, TK_RPAREN, "')'"))
        return NULL;

    if (args.count != (size_t)sym->param_count) {
        perr(p, name_tok->line, name_tok->col,
             "函数 %.*s 需要 %d 个参数，但调用了 %zu 个",
             (int)name_tok->len, name_tok->lexeme, sym->param_count, args.count);
        return NULL;
    }

    Ast *n = new_ast(p, AST_CALL, name_tok);
    n->call.id = sym->id;
    size_t argc = 0;
    n->call.args = nl_freeze(p->arena, &args, &argc);
    n->call.arg_count = argc;
    n->bits = 64;
    return n;
}

/* 当前 token 是 '['；name_tok 是数组名 */
static Ast *parse_array_ref_after_name(Parser *p, const Token *name_tok)
{
    Symbol *sym = symtab_lookup(p->sym, name_tok->lexeme, name_tok->len);
    if (!sym) {
        perr(p, name_tok->line, name_tok->col, "未声明的变量 %.*s",
             (int)name_tok->len, name_tok->lexeme);
        return NULL;
    }
    if (sym->kind == SYM_FUNC) {
        perr(p, name_tok->line, name_tok->col, "函数 %.*s 不能使用下标",
             (int)name_tok->len, name_tok->lexeme);
        return NULL;
    }
    if (sym->kind != SYM_ARRAY) {
        perr(p, name_tok->line, name_tok->col,
             "变量 %.*s 不是数组，不能使用下标",
             (int)name_tok->len, name_tok->lexeme);
        return NULL;
    }

    adv(p); /* '[' */
    Ast *idx = parse_expression(p);
    if (!idx)
        return NULL;
    if (!expect(p, TK_RBRACK, "']'"))
        return NULL;

    int64_t index;
    if (fold_const(idx, &index) &&
        (index < 0 || (uint64_t)index >= sym->array_length)) {
        perr(p, idx->line, idx->column, "数组 %s 下标越界，长度为 %zu",
             sym->name, sym->array_length);
        return NULL;
    }

    Ast *n = new_ast(p, AST_ARRAY_REF, name_tok);
    n->array_ref.id = sym->id;
    n->array_ref.index = idx;
    n->bits = 64;
    return n;
}

/* ------------------------------------------------------------------ */
/* 语句                                                                */
/* ------------------------------------------------------------------ */

/* 解析 '{' ... '}'。new_scope 为 true 时新建一层作用域；
 * 函数体最外层传 false（形参与函数体最外层算同一层）。 */
static Ast *parse_block_braced(Parser *p, bool new_scope)
{
    const Token *lb = cur(p);
    if (!expect(p, TK_LBRACE, "'{'"))
        return NULL;
    if (new_scope)
        symtab_enter_scope(p->sym);

    NodeList items = {0};
    while (!at(p, TK_RBRACE) && !at(p, TK_EOF)) {
        Ast *it = at(p, TK_LONG) ? parse_local_decl(p) : parse_statement(p);
        if (!it)
            return NULL;
        nl_push(p->arena, &items, it);
    }

    if (!expect(p, TK_RBRACE, "'}'"))
        return NULL;
    if (new_scope)
        symtab_leave_scope(p->sym);

    Ast *blk = new_ast(p, AST_BLOCK, lb);
    size_t n = 0;
    blk->list.items = nl_freeze(p->arena, &items, &n);
    blk->list.count = n;
    return blk;
}

/* 当前 token 是 'long'（块内的局部变量声明） */
static Ast *parse_local_decl(Parser *p)
{
    adv(p); /* 'long' */

    if (!at(p, TK_IDENT)) {
        char desc[128];
        describe_token(cur(p), desc, sizeof desc);
        perr(p, cur(p)->line, cur(p)->col, "声明变量时期望名字，但遇到 %s", desc);
        return NULL;
    }
    const Token *name = adv(p);

    if (at(p, TK_LBRACK)) {
        perr(p, name->line, name->col, "不支持局部数组，数组只能声明在函数外");
        return NULL;
    }
    if (at(p, TK_SEMI)) {
        perr(p, name->line, name->col, "局部变量 %.*s 必须给初值",
             (int)name->len, name->lexeme);
        return NULL;
    }
    if (!at(p, TK_ASSIGN)) {
        char desc[128];
        describe_token(cur(p), desc, sizeof desc);
        perr(p, cur(p)->line, cur(p)->col, "声明局部变量时期望 '='，但遇到 %s", desc);
        return NULL;
    }
    adv(p); /* '=' */

    unsigned id = p->next_id++;
    Symbol *sym = symtab_declare(p->sym, name->lexeme, name->len, SYM_VAR, id, 0,
                                 name->line, name->col);
    if (!sym) {
        perr(p, name->line, name->col, "同一作用域内重复声明 %.*s",
             (int)name->len, name->lexeme);
        return NULL;
    }

    /* 先入表再解析初值：这样 long x = x + 1; 会查到“正在初始化的自己”并报错，
     * 而不是悄悄读到外层同名变量（与 C 的名字绑定一致）。 */
    sym->initializing = true;
    Ast *init = parse_expression(p);
    sym->initializing = false;
    if (!init)
        return NULL;

    if (!expect(p, TK_SEMI, "';'"))
        return NULL;

    p->local_count++;

    Ast *n = new_ast(p, AST_DECL, name);
    n->decl.id = id;
    n->decl.init = init;
    n->decl.is_global = false;
    n->decl.name = arena_strndup(p->arena, name->lexeme, name->len);
    return n;
}

static Ast *parse_if(Parser *p)
{
    const Token *kw = adv(p); /* 'if' */
    if (!expect(p, TK_LPAREN, "'('"))
        return NULL;
    Ast *cond = parse_expression(p);
    if (!cond)
        return NULL;
    if (!expect(p, TK_RPAREN, "')'"))
        return NULL;
    Ast *then_b = parse_statement(p);
    if (!then_b)
        return NULL;

    Ast *else_b = NULL;
    if (accept(p, TK_ELSE)) {
        else_b = parse_statement(p);
        if (!else_b)
            return NULL;
    }

    Ast *n = new_ast(p, AST_IF, kw);
    n->if_stmt.cond = cond;
    n->if_stmt.then_branch = then_b;
    n->if_stmt.else_branch = else_b;
    return n;
}

static Ast *parse_while(Parser *p)
{
    const Token *kw = adv(p); /* 'while' */
    if (!expect(p, TK_LPAREN, "'('"))
        return NULL;
    Ast *cond = parse_expression(p);
    if (!cond)
        return NULL;
    if (!expect(p, TK_RPAREN, "')'"))
        return NULL;
    Ast *body = parse_statement(p);
    if (!body)
        return NULL;

    Ast *n = new_ast(p, AST_WHILE, kw);
    n->while_stmt.cond = cond;
    n->while_stmt.body = body;
    return n;
}

static Ast *parse_return(Parser *p)
{
    const Token *kw = adv(p); /* 'return' */
    if (at(p, TK_SEMI)) {
        perr(p, kw->line, kw->col, "return 后面必须有表达式");
        return NULL;
    }
    Ast *v = parse_expression(p);
    if (!v)
        return NULL;
    if (!expect(p, TK_SEMI, "';'"))
        return NULL;

    Ast *n = new_ast(p, AST_RETURN, kw);
    n->value = v;
    return n;
}

/* 以标识符开头的语句：赋值或函数调用语句 */
static Ast *parse_ident_stmt(Parser *p)
{
    const Token *name = adv(p);

    /* 函数调用语句：f(...); */
    if (at(p, TK_LPAREN)) {
        Ast *call = parse_call_after_name(p, name);
        if (!call)
            return NULL;
        if (!expect(p, TK_SEMI, "';'"))
            return NULL;
        return call;
    }

    /* 数组元素赋值：a[i] = expr; */
    if (at(p, TK_LBRACK)) {
        Ast *ref = parse_array_ref_after_name(p, name);
        if (!ref)
            return NULL;
        if (!expect(p, TK_ASSIGN, "'='"))
            return NULL;
        Ast *rhs = parse_expression(p);
        if (!rhs)
            return NULL;
        if (!expect(p, TK_SEMI, "';'"))
            return NULL;

        Ast *n = new_ast(p, AST_ASSIGN, name);
        n->assign.lhs = ref;
        n->assign.rhs = rhs;
        return n;
    }

    /* 变量赋值：x = expr; */
    if (at(p, TK_ASSIGN)) {
        Symbol *sym = symtab_lookup(p->sym, name->lexeme, name->len);
        if (!sym) {
            perr(p, name->line, name->col, "未声明的变量 %.*s",
                 (int)name->len, name->lexeme);
            return NULL;
        }
        if (sym->kind == SYM_ARRAY) {
            perr(p, name->line, name->col, "数组 %.*s 必须带下标才能赋值",
                 (int)name->len, name->lexeme);
            return NULL;
        }
        if (sym->kind == SYM_FUNC) {
            perr(p, name->line, name->col, "函数 %.*s 不能赋值",
                 (int)name->len, name->lexeme);
            return NULL;
        }
        adv(p); /* '=' */

        Ast *lhs = new_ast(p, AST_VAR, name);
        lhs->id = sym->id;
        lhs->bits = 64;

        Ast *rhs = parse_expression(p);
        if (!rhs)
            return NULL;
        if (!expect(p, TK_SEMI, "';'"))
            return NULL;

        Ast *n = new_ast(p, AST_ASSIGN, name);
        n->assign.lhs = lhs;
        n->assign.rhs = rhs;
        return n;
    }

    char desc[128];
    describe_token(cur(p), desc, sizeof desc);
    perr(p, cur(p)->line, cur(p)->col,
         "标识符 %.*s 之后应为 '('（函数调用）、'['（数组元素）或 '='（赋值），但遇到 %s",
         (int)name->len, name->lexeme, desc);
    return NULL;
}

static Ast *parse_statement(Parser *p)
{
    const Token *t = cur(p);
    switch (t->kind) {
    case TK_LBRACE: return parse_block_braced(p, true);
    case TK_IF:     return parse_if(p);
    case TK_WHILE:  return parse_while(p);
    case TK_RETURN: return parse_return(p);
    case TK_IDENT:  return parse_ident_stmt(p);
    case TK_LONG:
        perr(p, t->line, t->col, "在分支或循环里声明变量时，必须用 '{' 括起来");
        return NULL;
    default: {
        char desc[128];
        describe_token(t, desc, sizeof desc);
        perr(p, t->line, t->col, "语句里出现意外的 %s", desc);
        return NULL;
    }
    }
}

/* ------------------------------------------------------------------ */
/* 顶层：函数定义、全局变量、全局数组                                   */
/* ------------------------------------------------------------------ */

/* 当前 token 为 '=' 或 ';'；前面已经吃掉 "long" 和名字 */
static Ast *parse_global_var(Parser *p, const Token *name)
{
    unsigned id = p->next_id++;
    Symbol *sym = symtab_declare(p->sym, name->lexeme, name->len, SYM_VAR, id, 0,
                                 name->line, name->col);
    if (!sym) {
        perr(p, name->line, name->col, "重复定义 %.*s", (int)name->len, name->lexeme);
        return NULL;
    }

    Ast *init = NULL;
    if (accept(p, TK_ASSIGN)) {
        const Token *start = cur(p);
        p->const_init++;
        Ast *expr = parse_expression(p);
        p->const_init--;
        if (!expr)
            return NULL;

        /* 全局初值在编译期算成 64 位常量，折叠成一个 AST_NUM 节点（bits=64）。
         * 这样后端只要看 init->kind == AST_NUM 就能输出 .quad 立即数。 */
        int64_t val = 0;
        if (!fold_const(expr, &val)) {
            perr(p, start->line, start->col, "全局变量的初值必须是常量表达式");
            return NULL;
        }
        Ast *num = new_ast(p, AST_NUM, start);
        num->number = val;
        num->bits = 64;
        init = num;
    }

    if (!expect(p, TK_SEMI, "';'"))
        return NULL;

    Ast *n = new_ast(p, AST_DECL, name);
    n->decl.id = id;
    n->decl.init = init; /* 没有初值时 NULL，后端按 0 处理 */
    n->decl.is_global = true;
    n->decl.name = arena_strndup(p->arena, name->lexeme, name->len);
    return n;
}

/* 当前 token 为 '['；前面已经吃掉 "long" 和名字 */
static Ast *parse_global_array(Parser *p, const Token *name)
{
    adv(p); /* '[' */

    if (!at(p, TK_INT_CONST)) {
        char desc[128];
        describe_token(cur(p), desc, sizeof desc);
        perr(p, cur(p)->line, cur(p)->col, "数组长度必须是正整数常量，但遇到 %s", desc);
        return NULL;
    }
    const Token *len_tok = adv(p);
    if (len_tok->value <= 0 || (uint64_t)len_tok->value > SIZE_MAX) {
        perr(p, len_tok->line, len_tok->col, "数组长度必须大于 0 且可表示为 size_t");
        return NULL;
    }
    if (!expect(p, TK_RBRACK, "']'"))
        return NULL;
    if (at(p, TK_ASSIGN)) {
        perr(p, cur(p)->line, cur(p)->col, "数组不支持初始化列表，元素初值都是 0");
        return NULL;
    }
    if (!expect(p, TK_SEMI, "';'"))
        return NULL;

    unsigned id = p->next_id++;
    Symbol *sym = symtab_declare(p->sym, name->lexeme, name->len, SYM_ARRAY, id, 0,
                                 name->line, name->col);
    if (!sym) {
        perr(p, name->line, name->col, "重复定义 %.*s", (int)name->len, name->lexeme);
        return NULL;
    }

    sym->array_length = (size_t)len_tok->value;
    Ast *n = new_ast(p, AST_ARRAY_DECL, name);
    n->array_decl.id = id;
    n->array_decl.name = arena_strndup(p->arena, name->lexeme, name->len);
    n->array_decl.length = (size_t)len_tok->value;
    n->array_decl.init = 0;
    return n;
}

/* 当前 token 为 '('；前面已经吃掉 "long" 和名字 */
static Ast *parse_func_def(Parser *p, const Token *name)
{
    if (symtab_lookup_global(p->sym, name->lexeme, name->len)) {
        perr(p, name->line, name->col, "重复定义 %.*s", (int)name->len, name->lexeme);
        return NULL;
    }

    unsigned fid = p->next_id++; /* 函数的 id 在名字出现处分配，先于它的形参与局部量 */

    adv(p); /* '(' */

    /* 函数作用域：形参与函数体最外层共享这一层 */
    symtab_enter_scope(p->sym);

    NodeList params = {0};
    unsigned param_count = 0;

    if (!at(p, TK_RPAREN)) {
        for (;;) {
            if (!expect(p, TK_LONG, "'long'（形参类型）"))
                return NULL;
            if (!at(p, TK_IDENT)) {
                char desc[128];
                describe_token(cur(p), desc, sizeof desc);
                perr(p, cur(p)->line, cur(p)->col, "形参名必须是标识符，但遇到 %s", desc);
                return NULL;
            }
            const Token *pn = adv(p);
            unsigned pid = p->next_id++;
            Symbol *ps = symtab_declare(p->sym, pn->lexeme, pn->len, SYM_PARAM, pid, 0,
                                        pn->line, pn->col);
            if (!ps) {
                perr(p, pn->line, pn->col, "同一作用域内重复声明 %.*s",
                     (int)pn->len, pn->lexeme);
                return NULL;
            }
            param_count++;
            Ast *node = new_ast(p, AST_PARAM, pn);
            node->param.id = pid;
            node->param.name = arena_strndup(p->arena, pn->lexeme, pn->len);
            node->param.position = param_count;
            nl_push(p->arena, &params, node);

            if (!accept(p, TK_COMMA))
                break;
        }
    }

    if (!expect(p, TK_RPAREN, "')'"))
        return NULL;

    if (at(p, TK_SEMI)) {
        const Token *s = cur(p);
        perr(p, s->line, s->col, "不支持函数原型：函数必须先给出函数体 {...} 才能被调用");
        return NULL;
    }
    if (!at(p, TK_LBRACE)) {
        char desc[128];
        describe_token(cur(p), desc, sizeof desc);
        perr(p, cur(p)->line, cur(p)->col, "函数头之后期望 '{'，但遇到 %s", desc);
        return NULL;
    }

    const char *fname = arena_strndup(p->arena, name->lexeme, name->len);
    const char *saved_func = p->cur_func;
    unsigned saved_locals = p->local_count;
    p->cur_func = fname;
    p->local_count = 0;

    /* 函数体最外层不新开作用域（与形参同一层） */
    Ast *body = parse_block_braced(p, false);

    unsigned locals = p->local_count;
    p->cur_func = saved_func;
    p->local_count = saved_locals;

    if (!body)
        return NULL;

    /* 函数体最外层最后一项必须是 return 表达式; */
    if (body->list.count == 0) {
        perr(p, body->line, body->column,
             "函数 %.*s 的函数体不能为空，最后必须写 return 表达式;",
             (int)name->len, name->lexeme);
        return NULL;
    }
    const Ast *last = body->list.items[body->list.count - 1];
    if (last->kind != AST_RETURN) {
        perr(p, last->line, last->column,
             "函数 %.*s 的最后一条语句必须是 return 表达式;",
             (int)name->len, name->lexeme);
        return NULL;
    }

    symtab_leave_scope(p->sym);

    /* 定义完之后才登记：这样函数体里查不到自己，天然禁止递归 */
    if (!symtab_declare(p->sym, name->lexeme, name->len, SYM_FUNC, fid,
                        (int)param_count, name->line, name->col)) {
        perr(p, name->line, name->col, "重复定义 %.*s", (int)name->len, name->lexeme);
        return NULL;
    }

    Ast *fn = new_ast(p, AST_FUNC, name);
    fn->func.name = fname;
    fn->func.param_count = param_count;
    fn->func.body = body;
    fn->func.id = fid;
    size_t pc = 0;
    fn->func.params = nl_freeze(p->arena, &params, &pc);
    fn->func.local_count = locals;
    return fn;
}

/* 一个顶层声明。已吃掉开头的 "long" 与名字之后，按紧随的 token 分流。 */
static Ast *parse_top_decl(Parser *p)
{
    const Token *lt = cur(p);
    if (lt->kind != TK_LONG) {
        char desc[128];
        describe_token(lt, desc, sizeof desc);
        perr(p, lt->line, lt->col,
             "顶层只能出现以 'long' 开头的函数定义、全局变量或全局数组，遇到 %s", desc);
        return NULL;
    }
    adv(p); /* 'long' */

    if (!at(p, TK_IDENT)) {
        char desc[128];
        describe_token(cur(p), desc, sizeof desc);
        perr(p, cur(p)->line, cur(p)->col, "期望名字，但遇到 %s", desc);
        return NULL;
    }
    const Token *name = adv(p);

    switch (cur(p)->kind) {
    case TK_LPAREN: return parse_func_def(p, name);
    case TK_LBRACK: return parse_global_array(p, name);
    case TK_ASSIGN:
    case TK_SEMI:   return parse_global_var(p, name);
    default: {
        const Token *t = cur(p);
        char desc[128];
        describe_token(t, desc, sizeof desc);
        perr(p, t->line, t->col,
             "顶层 \"long 名字\" 之后只能是 '('（函数）、'['（数组）、'='（初值）或 ';'，但遇到 %s",
             desc);
        return NULL;
    }
    }
}

static Ast *parse_program(Parser *p)
{
    NodeList items = {0};

    while (!at(p, TK_EOF)) {
        Ast *d = parse_top_decl(p);
        if (!d)
            return NULL;
        nl_push(p->arena, &items, d);
    }

    /* 入口检查：有且只有一个 long main()，无参数 */
    Symbol *m = symtab_lookup_global(p->sym, "main", 4);
    if (!m) {
        const Token *eof = cur(p);
        perr(p, eof->line, eof->col, "缺少入口函数 long main()");
        return NULL;
    }
    if (m->kind != SYM_FUNC) {
        perr(p, m->line, m->col, "main 必须是函数 long main()");
        return NULL;
    }
    if (m->param_count != 0) {
        perr(p, m->line, m->col, "main 不能带参数，必须写成 long main()");
        return NULL;
    }

    Ast *prog = &p->arena->root;
    *prog = (Ast){.kind = AST_PROGRAM, .line = 1, .column = 1};
    size_t count = 0;
    prog->list.items = nl_freeze(p->arena, &items, &count);
    prog->list.count = count;
    return prog;
}

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */

Ast *parse_tokens(const TokenList *tokens, const char *filename)
{
    AstArena *arena = arena_new();
    Symtab *sym = symtab_new();

    Parser p;
    memset(&p, 0, sizeof p);
    p.toks = tokens;
    p.pos = 0;
    p.filename = filename;
    p.arena = arena;
    p.sym = sym;
    p.next_id = 1;

    Ast *root = parse_program(&p);

    symtab_free(sym);

    if (!root || p.failed) {
        ast_free(&arena->root);
        return NULL;
    }
    return root;
}
//（注：内容由AI生成）
