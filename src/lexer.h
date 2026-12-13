#ifndef LEXER_H
#define LEXER_H

#include "minic.h"

// 单字符符号直接用字符编码，如 '+'。其他词使用 256 以上的编号。
enum { NUMBER = 256, IDENT, KW_LONG, KW_RETURN };
typedef struct {
    int kind, line;
    char text[64];
    int64_t value;
    bool is_long;
} Token;

void tokenize(const char *source);
const Token *peek(void);
const Token *expect(int kind);
bool take(int kind);
_Noreturn void error(int line, const char *reason);

#endif
