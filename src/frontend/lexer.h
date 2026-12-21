/* lexer.h — MiniC 词法分析器
 *
 * 对应 spec.md 第 1.2、1.3、3.1 节。
 * 用法：
 *     TokenList list = {0};
 *     if (!lex_file("input.c", &list)) { ... }   // 失败时已打印 file:line:col: 原因
 *     ... 遍历 list.data[0 .. list.count-1] ...
 *     token_list_free(&list);
 *
 * 词法单元种类名（token_kind_name）与 spec 3.1 的表一致：RETURN、IDENT、LE、INT_CONST、SEMI、EOF。
 */
#ifndef MINIC_LEXER_H
#define MINIC_LEXER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    TK_EOF = 0,
    TK_IDENT,
    TK_INT_CONST,
    /* 关键字 */
    TK_LONG,
    TK_IF,
    TK_ELSE,
    TK_WHILE,
    TK_RETURN,
    /* 运算符 */
    TK_PLUS,      /* +  */
    TK_MINUS,     /* -  */
    TK_STAR,      /* *  */
    TK_BITAND,    /* &  */
    TK_BITOR,     /* |  */
    TK_BITXOR,    /* ^  */
    TK_BITNOT,    /* ~  */
    TK_NOT,       /* !  */
    TK_LT,        /* <  */
    TK_LE,        /* <= */
    TK_GT,        /* >  */
    TK_GE,        /* >= */
    TK_EQ,        /* == */
    TK_NE,        /* != */
    TK_AND,       /* && */
    TK_OR,        /* || */
    TK_ASSIGN,    /* =  */
    /* 分隔符 */
    TK_LPAREN,    /* (  */
    TK_RPAREN,    /* )  */
    TK_LBRACE,    /* {  */
    TK_RBRACE,    /* }  */
    TK_LBRACK,    /* [  */
    TK_RBRACK,    /* ]  */
    TK_SEMI,      /* ;  */
    TK_COMMA,     /* ,  */
    TK_KIND_COUNT
} TokKind;

/* 一个词法单元。
 * lexeme 指向 TokenList.source 里的原文，不单独分配，生命周期跟随 TokenList。
 * line/col 是该单元第一个字符的位置，从 1 开始（制表符按 1 列算）。
 * value/bits 仅对 TK_INT_CONST 有定义：
 *   value = 数值（0 .. 9223372036854775807）
 *   bits  = 32 或 64（spec 1.3：无后缀且 <= 2147483647 为 32，否则 64）
 */
typedef struct {
    TokKind kind;
    const char *lexeme;
    size_t len;
    unsigned line;
    unsigned col;
    int64_t value;
    unsigned bits;
} Token;

typedef struct {
    Token *data;
    size_t count;
    size_t cap;
    char *source;    /* 源文本副本，token 的 lexeme 指向这里；由 token_list_free 释放 */
} TokenList;

/* 读取文件并切成 token 数组（末尾恰好一个 TK_EOF）。
 * 词法有错时：向 stderr 打印 "文件名:行:列: 原因"，返回 false，不保留半成品。 */
bool lex_file(const char *path, TokenList *out);

/* 同 lex_file，但源文本由调用者以 C 字符串给出；filename 仅用于报错。 */
bool lex_string(const char *src, const char *filename, TokenList *out);

void token_list_free(TokenList *list);

/* 种类名，如 TK_LE -> "LE"、TK_INT_CONST -> "INT_CONST"（见 spec 3.1）。 */
const char *token_kind_name(TokKind kind);

/* 统一的诊断输出：stderr 打印 "file:line:col: 原因\n"（spec 1.10）。
 * 供 lexer 与后续 parser / 语义检查共用。 */
void diag_error(const char *file, unsigned line, unsigned col, const char *fmt, ...);

#endif /* MINIC_LEXER_H */
//（注：内容由AI生成）
