#include "minic.h"
#include <inttypes.h>

// 两个 int 相加或相减仍按 32 位计算。保留低 32 位，再按符号位扩展到 64 位。
// (low32 ^ 0x80000000) - 0x80000000 使负数的高 32 位重新变成全 1。
static void sign_extend_int(FILE *out) {
    fputs("    irmovq $4294967295, %rcx\n"
          "    andq %rcx, %rax\n"
          "    irmovq $2147483648, %rcx\n"
          "    xorq %rcx, %rax\n"
          "    subq %rcx, %rax\n", out);
}

// 约定：无论子树多复杂，返回时 %rax 保存它的值，%rsp 回到进入时的位置。
static void expr(FILE *out, const Node *n) {
    switch (n->kind) {
    case NUM:
        fprintf(out, "    irmovq $%" PRId64 ", %%rax\n", n->value);
        return;
    case VAR:
        fprintf(out, "    mrmovq -%d(%%rbp), %%rax\n", 8 * n->slot);
        return;
    case NEG:
        expr(out, n->left);
        fputs("    xorq %rcx, %rcx\n"
              "    subq %rax, %rcx\n"
              "    rrmovq %rcx, %rax\n", out);
        break;
    case ADD:
    case SUB:
        expr(out, n->left);
        fputs("    pushq %rax\n", out);     // 保存左值，右边可能也要使用 %rax
        expr(out, n->right);
        fputs("    popq %rcx\n", out);      // %rcx = 左值，%rax = 右值
        if (n->kind == ADD)
            fputs("    addq %rcx, %rax\n", out);
        else
            fputs("    subq %rax, %rcx\n"
                  "    rrmovq %rcx, %rax\n", out);
        break;
    default:
        // 语句由 generate 处理。
        return;
    }
    if (!n->is_long) sign_extend_int(out);
}

void generate(FILE *out, Program program) {
    fputs("    .pos 0\n"
          "    irmovq stack, %rsp\n"
          "    call main\n"
          "    halt\n\n"
          "main:\n"
          "    pushq %rbp\n"
          "    rrmovq %rsp, %rbp\n", out);
    if (program.locals)
        fprintf(out, "    irmovq $%d, %%rcx\n    subq %%rcx, %%rsp\n",
                8 * program.locals);

    for (const Node *s = program.first; s; s = s->next) {
        expr(out, s->left);
        if (s->kind == DECL || s->kind == ASSIGN)
            fprintf(out, "    rmmovq %%rax, -%d(%%rbp)\n", 8 * s->slot);
        // 最后一条 return 的结果已经在 %rax 里。
    }
    fputs("    rrmovq %rbp, %rsp\n"
          "    popq %rbp\n"
          "    ret\n\n"
          "    .pos 0x1f00\n"
          "stack:\n", out);
}
