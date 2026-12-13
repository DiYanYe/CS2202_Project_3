#include "lexer.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static Token tokens[1024];
static int current;

_Noreturn void error(int line, const char *reason) {
    fprintf(stderr, "line %d: %s\n", line, reason);
    exit(1);
}

void tokenize(const char *source) {
    const char *p = source;
    int count = 0, line = 1;
    current = 0;
    while (*p) {
        if (isspace((unsigned char)*p)) {
            if (*p++ == '\n') line++;
            continue;
        }
        if (p[0] == '/' && p[1] == '/') {
            while (*p && *p != '\n') p++;
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) {
                if (*p++ == '\n') line++;
            }
            if (!*p) error(line, "unterminated comment");
            p += 2;
            continue;
        }
        if (count >= 1023) error(line, "too many tokens");
        Token *t = &tokens[count++];
        *t = (Token){.line = line};
        const char *start = p;
        if (isdigit((unsigned char)*p)) {
            if (*p == '0' && isdigit((unsigned char)p[1]))
                error(line, "use decimal numbers without leading zeros");
            char *end;
            errno = 0;
            t->value = strtoll(p, &end, 10);
            if (errno == ERANGE) error(line, "integer too large");
            p = end;
            t->kind = NUMBER;
            t->is_long = t->value > INT32_MAX || *p == 'L' || *p == 'l';
            if (*p == 'L' || *p == 'l') p++;
        } else if (isalpha((unsigned char)*p) || *p == '_') {
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            t->kind = IDENT;
        } else {
            if (!strchr("(){};=+-", *p)) error(line, "unsupported character");
            if ((*p == '+' || *p == '-') && p[1] == *p)
                error(line, "++ and -- are not supported");
            t->kind = *p++;
        }
        size_t n = (size_t)(p - start);
        if (n >= sizeof t->text) error(line, "token too long");
        memcpy(t->text, start, n);
        if (!strcmp(t->text, "long")) t->kind = KW_LONG;
        if (!strcmp(t->text, "return")) t->kind = KW_RETURN;
    }
    tokens[count] = (Token){.line = line};  // kind == 0 表示文件结束
}

const Token *peek(void) { return &tokens[current]; }

bool take(int kind) {
    if (peek()->kind != kind) return false;
    current++;
    return true;
}

const Token *expect(int kind) {
    const Token *t = peek();
    if (!take(kind)) {
        if (kind > 0 && kind < 128)
            fprintf(stderr, "line %d: expected '%c' before '%s'\n",
                    t->line, kind, t->text);
        else
            fprintf(stderr, "line %d: expected %s before '%s'\n", t->line,
                    kind == IDENT ? "a name" : kind == KW_LONG ? "long" :
                    kind == KW_RETURN ? "return" : "end of input", t->text);
        exit(1);
    }
    return t;
}
