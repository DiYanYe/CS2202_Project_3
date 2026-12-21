/* symtab.c — 作用域栈与名字表实现 */
#include "symtab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Symbol *syms;
    size_t count;
    size_t cap;
} Scope;

struct Symtab {
    Scope *scopes;   /* scopes[0] 是全局作用域，scopes[depth-1] 是最内层 */
    size_t depth;
    size_t cap;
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

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) {
        fprintf(stderr, "内存不足\n");
        exit(1);
    }
    return q;
}

static bool name_eq(const char *sym_name, const char *name, size_t len)
{
    return strlen(sym_name) == len && memcmp(sym_name, name, len) == 0;
}

Symtab *symtab_new(void)
{
    Symtab *st = xmalloc(sizeof *st);
    memset(st, 0, sizeof *st);
    st->cap = 8;
    st->scopes = xmalloc(st->cap * sizeof *st->scopes);
    memset(st->scopes, 0, st->cap * sizeof *st->scopes);
    st->depth = 1; /* 全局作用域 */
    return st;
}

void symtab_free(Symtab *st)
{
    if (!st)
        return;
    for (size_t d = 0; d < st->depth; d++) {
        for (size_t i = 0; i < st->scopes[d].count; i++)
            free(st->scopes[d].syms[i].name);
        free(st->scopes[d].syms);
    }
    free(st->scopes);
    free(st);
}

void symtab_enter_scope(Symtab *st)
{
    if (st->depth == st->cap) {
        st->cap *= 2;
        st->scopes = xrealloc(st->scopes, st->cap * sizeof *st->scopes);
        memset(st->scopes + st->depth, 0, (st->cap - st->depth) * sizeof *st->scopes);
    }
    memset(&st->scopes[st->depth], 0, sizeof st->scopes[st->depth]);
    st->depth++;
}

void symtab_leave_scope(Symtab *st)
{
    if (st->depth <= 1) /* 全局作用域不弹 */
        return;
    Scope *sc = &st->scopes[st->depth - 1];
    for (size_t i = 0; i < sc->count; i++)
        free(sc->syms[i].name);
    free(sc->syms);
    memset(sc, 0, sizeof *sc);
    st->depth--;
}

Symbol *symtab_declare(Symtab *st, const char *name, size_t len, SymKind kind,
                       unsigned id, int param_count, unsigned line, unsigned col)
{
    Scope *sc = &st->scopes[st->depth - 1];

    for (size_t i = 0; i < sc->count; i++) {
        if (name_eq(sc->syms[i].name, name, len))
            return NULL; /* 同一作用域重名 */
    }

    if (sc->count == sc->cap) {
        size_t nc = sc->cap ? sc->cap * 2 : 8;
        sc->syms = xrealloc(sc->syms, nc * sizeof *sc->syms);
        sc->cap = nc;
    }

    Symbol *s = &sc->syms[sc->count++];
    memset(s, 0, sizeof *s);
    s->name = xmalloc(len + 1);
    memcpy(s->name, name, len);
    s->name[len] = '\0';
    s->kind = kind;
    s->id = id;
    s->param_count = param_count;
    s->line = line;
    s->col = col;
    s->initializing = false;
    return s;
}

Symbol *symtab_lookup(Symtab *st, const char *name, size_t len)
{
    for (size_t d = st->depth; d > 0; d--) {
        Scope *sc = &st->scopes[d - 1];
        for (size_t i = 0; i < sc->count; i++) {
            if (name_eq(sc->syms[i].name, name, len))
                return &sc->syms[i];
        }
    }
    return NULL;
}

Symbol *symtab_lookup_global(Symtab *st, const char *name, size_t len)
{
    Scope *sc = &st->scopes[0];
    for (size_t i = 0; i < sc->count; i++) {
        if (name_eq(sc->syms[i].name, name, len))
            return &sc->syms[i];
    }
    return NULL;
}
//（注：内容由AI生成）
