/* 只链接 src/backend 和公共头文件。构建与运行命令见 report/backend.md。 */
#define _POSIX_C_SOURCE 200809L
#include "codegen.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const struct {
    const char *name;
    CodegenOptions opts;
} modes[] = {
    {"-O0", {0}},
    {"--opt=mul",  {.opt_mul = true}},
    {"--opt=loop", {.opt_loop = true}},
    {"--opt=cmov", {.opt_cmov = true}},
    {"-O1", {.opt_mul = true, .opt_loop = true, .opt_cmov = true}}
};

static char dir[] = "/tmp/minic-backend-XXXXXX";
static char path[sizeof dir + 16];
static const char *test, *mode;
static bool simulate;

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s %s 第 %d 行失败: %s\n现场保留在 %s\n", \
                test, mode, __LINE__, #expr, dir); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

/* 复合字面量的生命周期覆盖所在测试函数。节点、列表都不用前端分配或释放。 */
#define NODE(k, ...) (&(const Ast){.kind = (k), .line = __LINE__, .column = 1, __VA_ARGS__})
#define ITEMS(...) ((const Ast *const[]){__VA_ARGS__})
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define BLOCK(...) NODE(AST_BLOCK, .list = {ITEMS(__VA_ARGS__), COUNT(ITEMS(__VA_ARGS__))})
#define PROGRAM(...) NODE(AST_PROGRAM, .list = {ITEMS(__VA_ARGS__), COUNT(ITEMS(__VA_ARGS__))})
#define NUM(x) NODE(AST_NUM, .bits = 32, .number = (x))
#define VAR(i) NODE(AST_VAR, .bits = 64, .id = (i))
#define CALL(i) NODE(AST_CALL, .bits = 64, .call = {.id = (i)})
#define BIN(op_, a, b, w) NODE(AST_BINOP, .bits = (w), .calc_bits = 64, .binary = {op_, a, b})
#define SET(a, b) NODE(AST_ASSIGN, .assign = {a, b})
#define RET(x) NODE(AST_RETURN, .value = (x))
#define FUNC(i, nm, block) \
    NODE(AST_FUNC, .func = {.name = (nm), .param_count = 0, .body = (block), \
                            .id = (i), .params = NULL, .local_count = 0})

static char *read_ys(void)
{
    FILE *file = fopen(path, "r");
    CHECK(file && fseek(file, 0, SEEK_END) == 0);
    long size = ftell(file);
    CHECK(size > 0);
    rewind(file);
    char *ys = malloc((size_t)size + 1);
    CHECK(ys && fread(ys, 1, (size_t)size, file) == (size_t)size);
    ys[size] = '\0';
    CHECK(fclose(file) == 0);
    return ys;
}

static char *generate(const Ast *root, const CodegenOptions *opts)
{
    CHECK(y86_generate(root, test, path, opts) == 0);
    char *ys = read_ys();
    CHECK(strstr(ys, ".pos 0\n    irmovq stack, %rsp\n    call main\n    halt\n") == ys);
    CHECK(strstr(ys, "\nmain:\n") && strstr(ys, "\n.pos 0x2000\nstack:\n"));
    return ys;
}

static size_t occurrences(const char *text, const char *part)
{
    size_t count = 0;
    while ((text = strstr(text, part))) {
        ++count;
        text += strlen(part);
    }
    return count;
}

typedef struct {
    int64_t result;
    uint64_t g, buf[2];
} Expected;

/* 只在测试副本的入口加指令。给保存寄存器不同的初值，防止错误清零也能通过。
 * main 返回后把全局变量读到空闲的调用者保存寄存器，保留 %rax 和 %rsp。 */
#define TOOL_PATH "PATH=\"$PATH:$PWD/archlab-handout/sim/misc\"; "
static void run_ys(const char *ys, Expected expected)
{
    if (!simulate)
        return;

    char probe[sizeof dir + 16], object[sizeof dir + 16];
    snprintf(probe, sizeof probe, "%s/probe.ys", dir);
    snprintf(object, sizeof object, "%s/probe.yo", dir);
    const char *call = strstr(ys, "    call main\n");
    CHECK(call);
    FILE *out = fopen(probe, "w");
    CHECK(out);
    CHECK(fwrite(ys, 1, (size_t)(call - ys), out) == (size_t)(call - ys));
    fputs("    irmovq $11, %rbp\n    irmovq $12, %rbx\n"
          "    irmovq $13, %r12\n    irmovq $14, %r13\n    irmovq $15, %r14\n"
          "    call main\n", out);
    bool has_g = strstr(ys, "\nGg:\n") != NULL;
    bool has_buf = strstr(ys, "\nGbuf:\n") != NULL;
    if (has_g)
        fputs("    irmovq Gg, %r10\n    mrmovq 0(%r10), %r8\n", out);
    if (has_buf)
        fputs("    irmovq Gbuf, %r10\n    mrmovq 0(%r10), %r9\n"
              "    mrmovq 8(%r10), %r11\n", out);
    fputs(call + strlen("    call main\n"), out);
    CHECK(!ferror(out) && fclose(out) == 0);

    /* yis 只打印相对初始值 0 有变化的寄存器。 */
    struct { const char *name; uint64_t want, got; } reg[] = {
        {"%rax", (uint64_t)expected.result, 0}, {"%rsp", 0x2000, 0}, {"%rbp", 11, 0},
        {"%rbx", 12, 0}, {"%r12", 13, 0}, {"%r13", 14, 0}, {"%r14", 15, 0},
        {has_g ? "%r8" : NULL, expected.g, 0},
        {has_buf ? "%r9" : NULL, expected.buf[0], 0},
        {has_buf ? "%r11" : NULL, expected.buf[1], 0}
    };
    char cmd[256], line[256], name[16];
    snprintf(cmd, sizeof cmd, TOOL_PATH "yas %s && yis %s 1000000", probe, object);
    FILE *pipe = popen(cmd, "r");
    CHECK(pipe);
    bool halted = false;
    while (fgets(line, sizeof line, pipe)) {
        uint64_t before, after;
        if (strstr(line, "Status 'HLT'"))
            halted = true;
        if (sscanf(line, "%15[^:]: %" SCNx64 " %" SCNx64, name, &before, &after) != 3)
            continue;
        for (size_t i = 0; i < COUNT(reg); ++i)
            if (reg[i].name && strcmp(name, reg[i].name) == 0)
                reg[i].got = after;
    }
    CHECK(pclose(pipe) == 0 && halted);
    for (size_t i = 0; i < COUNT(reg); ++i) {
        if (!reg[i].name) {
            CHECK(reg[i].want == 0);
            continue;
        }
        if (reg[i].got != reg[i].want)
            fprintf(stderr, "%s 实际 0x%" PRIx64 "，期望 0x%" PRIx64 "\n",
                    reg[i].name, reg[i].got, reg[i].want);
        CHECK(reg[i].got == reg[i].want);
    }
    CHECK(remove(probe) == 0 && remove(object) == 0);
}

static void test_width(void)
{
    test = "width.c";
    const Ast *sum = NODE(AST_BINOP, .bits = 32, .calc_bits = 32,
                          .binary = {AST_OP_ADD, NUM(INT32_MAX), NUM(1)});
    const Ast *root = PROGRAM(FUNC(1, "main", BLOCK(RET(sum))));
    char *baseline = generate(root, NULL);
    char *explicit_o0 = generate(root, &modes[0].opts);
    CHECK(strcmp(baseline, explicit_o0) == 0);
    CHECK(strstr(baseline, "addq %rcx, %rax"));
    CHECK(strstr(baseline, "irmovq $0xffffffff, %r10"));
    run_ys(baseline, (Expected){.result = INT32_MIN});
    free(explicit_o0);
    free(baseline);

    /* 仅把右边的 1 改为 1L，结果就不能按 32 位截断。 */
    const Ast *one = NODE(AST_NUM, .bits = 64, .number = 1);
    const Ast *wide = BIN(AST_OP_ADD, NUM(INT32_MAX), one, 64);
    char *ys = generate(PROGRAM(FUNC(1, "main", BLOCK(RET(wide)))), NULL);
    CHECK(!strstr(ys, "irmovq $0xffffffff, %r10"));
    run_ys(ys, (Expected){.result = INT64_C(2147483648)});
    free(ys);
}

/* long g; long next() { g = g + 1; return g; } */
#define GLOBAL_G NODE(AST_DECL, .decl = {.id = 1, .name = "g", .is_global = true})
#define NEXT_FN FUNC(2, "next", BLOCK(SET(VAR(1), BIN(AST_OP_ADD, VAR(1), NUM(1), 64)), RET(VAR(1))))
#define IF_RETURN(cond, value_) NODE(AST_IF, .if_stmt = {cond, RET(value_), NULL})

static void test_call(const CodegenOptions *opts)
{
    test = "six.c";
    /* check(next(), ..., next()) 的六个形参必须分别为 1 到 6。 */
    const Ast *params[] = {
        NODE(AST_PARAM, .param = {4, "a", 1}), NODE(AST_PARAM, .param = {5, "b", 2}),
        NODE(AST_PARAM, .param = {6, "c", 3}), NODE(AST_PARAM, .param = {7, "d", 4}),
        NODE(AST_PARAM, .param = {8, "e", 5}), NODE(AST_PARAM, .param = {9, "f", 6})
    };
    const Ast *args[] = {CALL(2), CALL(2), CALL(2), CALL(2), CALL(2), CALL(2)};
    /* 返回第一个错位的参数序号，全部正确时走提前返回路径。 */
    const Ast *body = BLOCK(
        IF_RETURN(BIN(AST_OP_NE, VAR(4), NUM(1), 32), NUM(1)),
        IF_RETURN(BIN(AST_OP_NE, VAR(5), NUM(2), 32), NUM(2)),
        IF_RETURN(BIN(AST_OP_NE, VAR(6), NUM(3), 32), NUM(3)),
        IF_RETURN(BIN(AST_OP_NE, VAR(7), NUM(4), 32), NUM(4)),
        IF_RETURN(BIN(AST_OP_NE, VAR(8), NUM(5), 32), NUM(5)),
        IF_RETURN(BIN(AST_OP_EQ, VAR(9), NUM(6), 32), NUM(42)),
        RET(NUM(6)));
    const Ast *check = NODE(AST_FUNC, .func = {.id = 3, .name = "check", .params = params,
                                                .param_count = COUNT(params), .body = body});
    const Ast *call = NODE(AST_CALL, .bits = 64, .call = {3, args, COUNT(args)});
    const Ast *root = PROGRAM(GLOBAL_G, NEXT_FN, check, FUNC(10, "main", BLOCK(RET(call))));
    char *ys = generate(root, opts);
    CHECK(occurrences(ys, "call Fnext\n") == 6);
    CHECK(strstr(ys, "rmmovq %rdi, -8(%rbp)\n    rmmovq %rsi, -16(%rbp)\n"
                     "    rmmovq %rdx, -24(%rbp)\n    rmmovq %rcx, -32(%rbp)"));
    CHECK(strstr(ys, "mrmovq 16(%rbp), %rax") && strstr(ys, "mrmovq 24(%rbp), %rax"));
    CHECK(strstr(ys, "mrmovq -48(%rbp), %r10\n    pushq %r10\n"
                     "    mrmovq -40(%rbp), %r10\n    pushq %r10"));
    /* 即使 main 的尾声会重置 %rsp，调用点本身也必须回收两个栈参数。 */
    CHECK(occurrences(ys, "pushq %r10\n") == 2);
    CHECK(strstr(ys, "call Fcheck\n    irmovq $16, %r10\n    addq %r10, %rsp"));
    CHECK(occurrences(ys, "pushq %rbp\n") == 3);
    CHECK(occurrences(ys, "rrmovq %rbp, %rsp\n    popq %rbp\n    ret\n") == 3);
    run_ys(ys, (Expected){.result = 42, .g = 6});
    free(ys);
}

static void test_effects(const CodegenOptions *opts)
{
    test = "effects.c";
    /* buf[g] = next() * 3;           // 先取地址，写入 buf[0]
     * while (next() < 4) buf[1] = buf[1] + g;  // 只累加 2 和 3
     * while (0) next();
     * if (0 && next()) return 99;
     * if (1 || next()) return next() * 0 + (next() == 6);
     * return 99; */
    const Ast *buf = NODE(AST_ARRAY_DECL, .array_decl = {3, "buf", 2, 0});
    const Ast *target = NODE(AST_ARRAY_REF, .bits = 64, .array_ref = {3, VAR(1)});
    const Ast *last = NODE(AST_ARRAY_REF, .bits = 64, .array_ref = {3, NUM(1)});
    const Ast *loop = NODE(AST_WHILE, .while_stmt = {
        BIN(AST_OP_LT, CALL(2), NUM(4), 32), SET(last, BIN(AST_OP_ADD, last, VAR(1), 64))});
    const Ast *zero = BIN(AST_OP_MUL, CALL(2), NUM(0), 64);
    const Ast *equal = BIN(AST_OP_EQ, CALL(2), NUM(6), 32);
    const Ast *body = BLOCK(
        SET(target, BIN(AST_OP_MUL, CALL(2), NUM(3), 64)), loop,
        NODE(AST_WHILE, .while_stmt = {NUM(0), CALL(2)}),
        IF_RETURN(BIN(AST_OP_AND, NUM(0), CALL(2), 32), NUM(99)),
        IF_RETURN(BIN(AST_OP_OR, NUM(1), CALL(2), 32), BIN(AST_OP_ADD, zero, equal, 64)),
        RET(NUM(99)));
    const Ast *root = PROGRAM(GLOBAL_G, NEXT_FN, buf, FUNC(4, "main", body));
    char *ys = generate(root, opts);
    CHECK(strstr(ys, ".align 8\nGg:\n    .quad 0x0\nGbuf:\n    .quad 0\n    .quad 0\n"));
    CHECK(occurrences(ys, "call Fnext\n") == 7);
    CHECK(occurrences(ys, "andq %r9, %rdx") == (opts->opt_mul ? 0u : 2u));
    CHECK((strstr(ys, "jl L") != NULL) == opts->opt_loop);
    CHECK((strstr(ys, "jge L") != NULL) == !opts->opt_loop);
    CHECK((strstr(ys, "cmove %r10, %rax") != NULL) == opts->opt_cmov);
    run_ys(ys, (Expected){.result = 1, .g = 6, .buf = {3, 5}});
    if (opts->opt_mul && opts->opt_loop && opts->opt_cmov) {
        /* 同一棵树重新生成，NULL 不能继承上次的 -O1 开关。 */
        char *defaults = generate(root, NULL);
        char *baseline = generate(root, &modes[0].opts);
        CHECK(strcmp(defaults, baseline) == 0 && strcmp(defaults, ys) != 0);
        free(defaults);
        free(baseline);
    }
    free(ys);
}

static void test_limit(void)
{
    test = "limit.c";
    /* 入口和 main 占 48 字节，返回地址和旧 %rbp 占 16 字节。
     * 1016 个 long 恰好填满余下的 8128 字节。 */
    Ast array = {.kind = AST_ARRAY_DECL, .line = 1, .column = 1,
                 .array_decl = {1, "data", 1016, 0}};
    const Ast *root = PROGRAM(&array, FUNC(2, "main", BLOCK(RET(NUM(0)))));
    char *before = generate(root, NULL);
    CHECK(occurrences(before, ".quad 0\n") == 1016);
    ++array.array_decl.length;
    CHECK(y86_generate(root, test, path, NULL) != 0);
    char *after = read_ys();
    CHECK(strcmp(before, after) == 0);
    free(before);
    free(after);
}

int main(int argc, char **argv)
{
    test = "setup";
    mode = "-O0";
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--simulate") != 0)) {
        fprintf(stderr, "用法: %s [--simulate]\n", argv[0]);
        return EXIT_FAILURE;
    }
    simulate = system(TOOL_PATH "command -v yas >/dev/null && command -v yis >/dev/null") == 0;
    if (!simulate && argc == 2) {
        fputs("缺少 yas 或 yis，无法执行 --simulate\n", stderr);
        return EXIT_FAILURE;
    }
    CHECK(mkdtemp(dir));
    snprintf(path, sizeof path, "%s/output.ys", dir);
    test_width();
    test_limit();
    for (size_t i = 0; i < COUNT(modes); ++i) {
        mode = modes[i].name;
        test_call(&modes[i].opts);
        test_effects(&modes[i].opts);
    }
    CHECK(remove(path) == 0 && rmdir(dir) == 0);
    puts(simulate ? "backend tests passed (5 modes, yas + yis)"
                  : "backend assembly tests passed (SKIP: missing yas or yis)");
    return 0;
}
