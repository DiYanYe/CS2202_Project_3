/* lexer.c — MiniC 词法分析器实现，见 lexer.h 与 spec.md 1.2 / 1.3 / 3.1 */
#include "lexer.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* 诊断                                                                */
/* ------------------------------------------------------------------ */

void diag_error(const char *file, unsigned line, unsigned col, const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "%s:%u:%u: ", file ? file : "<input>", line, col);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

/* ------------------------------------------------------------------ */
/* 字符分类（只用 ASCII 规则，不受 locale 影响）                        */
/* ------------------------------------------------------------------ */

static bool is_alpha_(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_digit_(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_alnum_(char c)
{
    return is_alpha_(c) || is_digit_(c);
}

/* ------------------------------------------------------------------ */
/* 关键字表                                                            */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *word;
    TokKind kind;
} Keyword;

static const Keyword MINIC_KEYWORDS[] = {
    {"long", TK_LONG},
    {"if", TK_IF},
    {"else", TK_ELSE},
    {"while", TK_WHILE},
    {"return", TK_RETURN},
};

/* spec 1.2：不能用 C 的关键字作名字。C11 全部关键字列出，命中即报错。
 * 注意其中 long/if/else/while/return 已是 MiniC 关键字，不会走到这里。 */
static const char *const C11_KEYWORDS[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short",
    "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
    "unsigned", "void", "volatile", "while",
    "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local",
    NULL
};

static bool word_equals(const char *word, const char *s, size_t len)
{
    return strlen(word) == len && memcmp(word, s, len) == 0;
}

static TokKind lookup_minic_keyword(const char *s, size_t len)
{
    for (size_t i = 0; i < sizeof MINIC_KEYWORDS / sizeof MINIC_KEYWORDS[0]; i++) {
        if (word_equals(MINIC_KEYWORDS[i].word, s, len))
            return MINIC_KEYWORDS[i].kind;
    }
    return TK_KIND_COUNT; /* 不是 MiniC 关键字 */
}

static bool is_c_keyword(const char *s, size_t len)
{
    for (size_t i = 0; C11_KEYWORDS[i] != NULL; i++) {
        if (word_equals(C11_KEYWORDS[i], s, len))
            return true;
    }
    return false;
}

/* ------------------------------------------------------------------ */
/* 扫描器状态                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *p;        /* 当前字符 */
    const char *end;      /* 源文本末尾（不含 '\0'） */
    const char *file;     /* 报错用文件名 */
    unsigned line;
    unsigned col;
    TokenList *out;
} Lexer;

/* 前进一个字符并维护行列：'\n' 换行，其余（含 \r、\t）列号 +1 */
static void bump(Lexer *lx)
{
    char c = *lx->p++;
    if (c == '\n') {
        lx->line++;
        lx->col = 1;
    } else {
        lx->col++;
    }
}

static bool emit(Lexer *lx, TokKind kind, const char *start, size_t len,
                 unsigned line, unsigned col)
{
    TokenList *l = lx->out;
    if (l->count == l->cap) {
        size_t ncap = l->cap ? l->cap * 2 : 64;
        Token *nd = realloc(l->data, ncap * sizeof *nd);
        if (!nd)
            return false;
        l->data = nd;
        l->cap = ncap;
    }
    Token *t = &l->data[l->count++];
    t->kind = kind;
    t->lexeme = start;
    t->len = len;
    t->line = line;
    t->col = col;
    t->value = 0;
    t->bits = 0;
    return true;
}

/* ------------------------------------------------------------------ */
/* 各部分扫描                                                          */
/* ------------------------------------------------------------------ */

/* 跳过空白与注释；遇到未闭合块注释返回 false */
static bool skip_space_and_comments(Lexer *lx)
{
    for (;;) {
        if (lx->p >= lx->end)
            return true;
        char c = *lx->p;

        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f' || c == '\n') {
            bump(lx);
            continue;
        }

        /* // 行注释：吃到换行之前 */
        if (c == '/' && lx->p + 1 < lx->end && lx->p[1] == '/') {
            while (lx->p < lx->end && *lx->p != '\n')
                bump(lx);
            continue;
        }

        /* 块注释：不嵌套，到第一个 * / 结束 */
        if (c == '/' && lx->p + 1 < lx->end && lx->p[1] == '*') {
            unsigned sl = lx->line, sc = lx->col;
            bump(lx); /* '/' */
            bump(lx); /* '*' */
            bool closed = false;
            while (lx->p < lx->end) {
                if (*lx->p == '*' && lx->p + 1 < lx->end && lx->p[1] == '/') {
                    bump(lx);
                    bump(lx);
                    closed = true;
                    break;
                }
                bump(lx);
            }
            if (!closed) {
                diag_error(lx->file, sl, sc, "块注释没有闭合");
                return false;
            }
            continue;
        }

        return true;
    }
}

static bool scan_ident_or_keyword(Lexer *lx)
{
    const char *start = lx->p;
    unsigned sl = lx->line, sc = lx->col;

    while (lx->p < lx->end && is_alnum_(*lx->p))
        bump(lx);
    size_t len = (size_t)(lx->p - start);

    TokKind kind = lookup_minic_keyword(start, len);
    if (kind == TK_KIND_COUNT) {
        if (is_c_keyword(start, len)) {
            diag_error(lx->file, sl, sc, "关键字 %.*s 不能用作名字", (int)len, start);
            return false;
        }
        kind = TK_IDENT;
    }
    return emit(lx, kind, start, len, sl, sc);
}

static bool scan_number(Lexer *lx)
{
    const char *start = lx->p;
    unsigned sl = lx->line, sc = lx->col;

    /* 除 0 本身外不加前导零：0 后面还跟数字就报错 */
    if (lx->p[0] == '0' && lx->p + 1 < lx->end && is_digit_(lx->p[1])) {
        diag_error(lx->file, sl, sc, "数字不能有前导零");
        return false;
    }

    uint64_t val = 0;
    while (lx->p < lx->end && is_digit_(*lx->p)) {
        unsigned d = (unsigned)(*lx->p - '0');
        if (val > ((uint64_t)INT64_MAX - d) / 10) {
            diag_error(lx->file, sl, sc, "整数超出范围");
            return false;
        }
        val = val * 10 + d;
        bump(lx);
    }

    bool has_suffix = false;
    if (lx->p < lx->end && (*lx->p == 'L' || *lx->p == 'l')) {
        has_suffix = true;
        bump(lx);
    }

    /* 后缀之后不能再跟字母、数字或下划线：拦住 7LL、123abc、0x10 */
    if (lx->p < lx->end && is_alnum_(*lx->p)) {
        diag_error(lx->file, sl, sc, "非法的数字写法");
        return false;
    }

    size_t len = (size_t)(lx->p - start);
    if (!emit(lx, TK_INT_CONST, start, len, sl, sc))
        return false;

    Token *t = &lx->out->data[lx->out->count - 1];
    t->value = (int64_t)val;
    t->bits = has_suffix ? 64u : (val <= 2147483647u ? 32u : 64u);
    return true;
}

static bool scan_operator_or_punct(Lexer *lx)
{
    const char *start = lx->p;
    unsigned sl = lx->line, sc = lx->col;
    char c = *lx->p;
    char n = (lx->p + 1 < lx->end) ? lx->p[1] : '\0';
    TokKind kind;
    size_t len = 1;

    if ((c == '+' || c == '-') && c == n) {
        diag_error(lx->file, sl, sc, "不支持运算符 %c%c", c, n);
        return false;
    }

    switch (c) {
    case '+': kind = TK_PLUS; break;
    case '-': kind = TK_MINUS; break;
    case '*': kind = TK_STAR; break;
    case '^': kind = TK_BITXOR; break;
    case '~': kind = TK_BITNOT; break;
    case '(': kind = TK_LPAREN; break;
    case ')': kind = TK_RPAREN; break;
    case '{': kind = TK_LBRACE; break;
    case '}': kind = TK_RBRACE; break;
    case '[': kind = TK_LBRACK; break;
    case ']': kind = TK_RBRACK; break;
    case ';': kind = TK_SEMI; break;
    case ',': kind = TK_COMMA; break;

    /* 可能是双字符的六个首字符 */
    case '=': kind = (n == '=') ? TK_EQ : TK_ASSIGN; break;
    case '!': kind = (n == '=') ? TK_NE : TK_NOT;    break;
    case '<': kind = (n == '=') ? TK_LE : TK_LT;     break;
    case '>': kind = (n == '=') ? TK_GE : TK_GT;     break;
    case '&': kind = (n == '&') ? TK_AND : TK_BITAND; break;
    case '|': kind = (n == '|') ? TK_OR : TK_BITOR;  break;

    default: {
        if (c >= 0x20 && c < 0x7f)
            diag_error(lx->file, sl, sc, "不支持的字符 '%c'", c);
        else
            diag_error(lx->file, sl, sc, "不支持的字符 0x%02X", (unsigned char)c);
        return false;
    }
    }

    if (kind == TK_EQ || kind == TK_NE || kind == TK_LE || kind == TK_GE ||
        kind == TK_AND || kind == TK_OR)
        len = 2;

    bump(lx);
    if (len == 2)
        bump(lx);
    return emit(lx, kind, start, len, sl, sc);
}

/* ------------------------------------------------------------------ */
/* 主循环                                                              */
/* ------------------------------------------------------------------ */

static bool lex_pass(Lexer *lx)
{
    for (;;) {
        if (!skip_space_and_comments(lx))
            return false;
        if (lx->p >= lx->end)
            break;

        char c = *lx->p;
        if (is_alpha_(c)) {
            if (!scan_ident_or_keyword(lx))
                return false;
        } else if (is_digit_(c)) {
            if (!scan_number(lx))
                return false;
        } else {
            if (!scan_operator_or_punct(lx))
                return false;
        }
    }

    /* 文件末尾恰好一个 EOF，位置为读完所有内容之后的 line/col */
    return emit(lx, TK_EOF, lx->p, 0, lx->line, lx->col);
}

/* 接管 buf 的所有权（成功失败都释放或由 list 持有） */
static bool lex_buffer(char *buf, size_t len, const char *filename, TokenList *out)
{
    memset(out, 0, sizeof *out);
    out->source = buf;

    const char *p = buf;
    const char *end = buf + len;

    /* 跳过 UTF-8 BOM，不计入列号 */
    if (len >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB &&
        (unsigned char)p[2] == 0xBF)
        p += 3;

    Lexer lx = {p, end, filename, 1, 1, out};
    if (!lex_pass(&lx)) {
        token_list_free(out);
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* 对外接口                                                            */
/* ------------------------------------------------------------------ */

static char *read_whole_file(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "%s: 无法打开文件\n", path);
        return NULL;
    }

    size_t cap = 4096, len = 0;
    char *buf = malloc(cap + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }

    for (;;) {
        if (len == cap) {
            cap *= 2;
            char *nb = realloc(buf, cap + 1);
            if (!nb) {
                free(buf);
                fclose(fp);
                return NULL;
            }
            buf = nb;
        }
        size_t n = fread(buf + len, 1, cap - len, fp);
        len += n;
        if (n == 0) {
            if (ferror(fp)) {
                fprintf(stderr, "%s: 读取失败\n", path);
                free(buf);
                fclose(fp);
                return NULL;
            }
            break;
        }
    }
    fclose(fp);
    buf[len] = '\0';
    *out_len = len;
    return buf;
}

bool lex_file(const char *path, TokenList *out)
{
    size_t len = 0;
    char *buf = read_whole_file(path, &len);
    if (!buf)
        return false;
    return lex_buffer(buf, len, path, out);
}

bool lex_string(const char *src, const char *filename, TokenList *out)
{
    size_t len = strlen(src);
    char *buf = malloc(len + 1);
    if (!buf)
        return false;
    memcpy(buf, src, len + 1);
    return lex_buffer(buf, len, filename, out);
}

void token_list_free(TokenList *list)
{
    if (!list)
        return;
    free(list->data);
    free(list->source);
    memset(list, 0, sizeof *list);
}

const char *token_kind_name(TokKind kind)
{
    static const char *const names[TK_KIND_COUNT] = {
        "EOF", "IDENT", "INT_CONST",
        "LONG", "IF", "ELSE", "WHILE", "RETURN",
        "PLUS", "MINUS", "STAR", "BITAND", "BITOR", "BITXOR", "BITNOT", "NOT",
        "LT", "LE", "GT", "GE", "EQ", "NE", "AND", "OR", "ASSIGN",
        "LPAREN", "RPAREN", "LBRACE", "RBRACE", "LBRACK", "RBRACK", "SEMI", "COMMA"
    };
    if ((int)kind < 0 || kind >= TK_KIND_COUNT)
        return "?";
    return names[kind];
}
//（注：内容由AI生成）
