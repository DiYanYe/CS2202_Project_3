#ifndef MINIC_FRONTEND_INTERNAL_H
#define MINIC_FRONTEND_INTERNAL_H

#include "frontend.h"
#include "lexer.h"

typedef struct AstArena AstArena;
Ast *parse_tokens(const TokenList *tokens, const char *filename);
bool fold_const(const Ast *expr, int64_t *out);

#endif
