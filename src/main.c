#include "lexer.h"
#include <string.h>

static char source[65537];

int main(int argc, char **argv) {
    bool show_tokens = argc == 3 && strcmp(argv[1], "--tokens") == 0;
    bool show_ast = argc == 3 && strcmp(argv[1], "--ast") == 0;
    bool compile = argc == 5 && strcmp(argv[1], "-O0") == 0 && strcmp(argv[3], "-o") == 0;
    if (!show_tokens && !show_ast && !compile) {
        fprintf(stderr, "usage: minicc -O0 input.c -o output.ys\n"
                        "       minicc --tokens input.c\n"
                        "       minicc --ast input.c\n");
        return 1;
    }

    FILE *input = fopen(argv[2], "rb");
    if (!input) { perror(argv[2]); return 1; }
    size_t size = fread(source, 1, sizeof source, input);
    int failed = ferror(input);
    fclose(input);
    if (failed || size == sizeof source || memchr(source, 0, size)) {
        fprintf(stderr, "expected a text file up to 64 KiB\n");
        return 1;
    }
    source[size] = 0;

    tokenize(source);                   // A：文本 → 词
    if (show_tokens) {
        while (peek()->kind) {
            const Token *t = expect(peek()->kind);
            printf("%s%s", t->text, peek()->kind ? " | " : "");
        }
        putchar('\n');
        return 0;
    }
    Program program = parse();          // A：词 → 语法树
    if (show_ast) {
        dump_tree(program.first, 0);
        return 0;
    }
    if (strcmp(argv[2], argv[4]) == 0) {
        fprintf(stderr, "input and output must differ\n");
        return 1;
    }
    FILE *out = fopen(argv[4], "w");
    if (!out) { perror(argv[4]); return 1; }
    generate(out, program);             // B：语法树 → 汇编
    failed = ferror(out);
    if (fclose(out) || failed) {
        fprintf(stderr, "cannot write %s\n", argv[4]);
        return 1;
    }
    return 0;
}
