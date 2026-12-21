#include "internal.h"

Ast *minic_parse(const char *source_name)
{
    TokenList tokens = {0};
    Ast *root = NULL;
    if (lex_file(source_name, &tokens))
        root = parse_tokens(&tokens, source_name);
    token_list_free(&tokens);
    return root;
}
