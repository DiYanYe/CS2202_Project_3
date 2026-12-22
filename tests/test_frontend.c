#include "internal.h"
#include <assert.h>
#include <stdio.h>

static Ast *parse(const char *source)
{
    TokenList tokens = {0};
    Ast *root = NULL;
    if (lex_string(source, "case.c", &tokens))
        root = parse_tokens(&tokens, "case.c");
    token_list_free(&tokens);
    return root;
}

int main(void)
{
    Ast *root = parse("long g = (2147483647 + 1); long a[2];"
                      "long f(long x) { { long x = 3; a[0] = x; } return x; }"
                      "long main() { long i = 1; a[i] = + +i; return f(a[1]) < 2; }");
    assert(root && root->kind == AST_PROGRAM && root->list.count == 4);
    const Ast *g = root->list.items[0]->decl.init;
    assert(g->kind == AST_NUM && g->number == INT32_MIN && g->bits == 64);
    assert(g->column == 10 && g->calc_bits == 0);
    const Ast *fn = root->list.items[2];
    assert(fn->func.id == 3 && fn->func.local_count == 1);
    assert(fn->func.params[0]->param.position == 1);
    const Ast *const *body = fn->func.body->list.items;
    assert(body[0]->list.items[1]->assign.rhs->id == 5);
    assert(body[1]->value->id == 4);
    const Ast *cmp = root->list.items[3]->func.body->list.items[2]->value;
    assert(cmp->bits == 32 && cmp->calc_bits == 64 && cmp->binary.left->call.id == 3);
    ast_free(root);
    ast_free(NULL);

    assert(!parse("long a[2]; long main(){ return a[-1]; }"));
    assert(!parse("long a[2]; long main(){ a[1+1] = 4; return 0; }"));
    assert(!parse("long a[2]; long main(){ return a[2147483647+1]; }"));
    assert(!parse("long main(){ long i=0; return ++i; }"));
    assert(!parse("long main(){ long i=0; return i--1; }"));
    assert(!parse("long main(){ long i=0; {long i=i;} return i; }"));
    puts("frontend tests passed");
    return 0;
}
