#include "internal.h"

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

/* 只报第一个错误，避免同一个问题沿着语法树反复打印。 */
bool cg_error(Backend *g, const Ast *node, const char *message)
{
    if (!g->failed) {
        fprintf(stderr, "%s:%u:%u: %s\n", g->source,
                node && node->line ? node->line : 1,
                node && node->column ? node->column : 1, message);
        g->failed = true;
    }
    return false;
}

void cg_emit(Backend *g, size_t bytes, const char *format, ...)
{
    if (g->planning || g->failed)
        return;
    if (bytes > Y86_MEMORY - g->pc) {
        cg_error(g, NULL, "代码和数据超过 Y86-64 的 8192 字节内存");
        return;
    }
    va_list args;
    va_start(args, format);
    vfprintf(g->out, format, args);
    va_end(args);
    fputc('\n', g->out);
    g->pc += bytes;
}

/* 跳转标签全程序唯一，和函数 Fxxx、全局变量 Gxxx 分开命名。 */
unsigned cg_label(Backend *g)
{
    return g->planning ? 0 : ++g->next_label;
}

void cg_mark(Backend *g, unsigned label)
{
    cg_emit(g, 0, "L%u:", label);
}

static bool generate(Backend *g, const Ast *program)
{
    cg_emit(g, 0, ".pos 0");
    cg_emit(g, 10, "    irmovq stack, %%rsp");
    cg_emit(g, 9, "    call main");
    cg_emit(g, 1, "    halt");

    if (!cg_layout_program(g, program))
        return false;

    /* 空栈位于可用内存的上界，第一次压栈才写入 0x1ff8。 */
    cg_emit(g, 0, "\n.pos 0x%x\nstack:", Y86_MEMORY);
    return !g->failed;
}

static bool replace_output(const char *temp, const char *path)
{
#ifdef _WIN32
    if (MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING))
        return true;
    fprintf(stderr, "%s: 替换输出文件失败 (Windows %lu)\n", path, GetLastError());
#else
    if (rename(temp, path) == 0)
        return true;
    fprintf(stderr, "%s: 替换输出文件失败: %s\n", path, strerror(errno));
#endif
    return false;
}

int y86_generate(const Ast *program, const char *source_name, const char *ys_path,
                 const CodegenOptions *options)
{
    Backend g = {.source = source_name ? source_name : "<AST>"};
    if (options)
        g.opts = *options;
    if (!program || program->kind != AST_PROGRAM ||
        !program->list.items || !program->list.count) {
        cg_error(&g, program, "需要包含 main 的完整程序");
        return 1;
    }
    if (!ys_path || !*ys_path || (source_name && strcmp(source_name, ys_path) == 0)) {
        fprintf(stderr, "%s: 需要与源文件分开的汇编输出路径\n", ys_path ? ys_path : "");
        return 1;
    }

    /* 同目录独占创建临时文件。生成、写入和关闭都成功后才替换目标。 */
    size_t len = strlen(ys_path);
    char *temp = len <= SIZE_MAX - sizeof ".tmp" ? malloc(len + sizeof ".tmp") : NULL;
    if (!temp) {
        fprintf(stderr, "%s: 无法分配临时路径\n", ys_path);
        return 1;
    }
    memcpy(temp, ys_path, len);
    memcpy(temp + len, ".tmp", sizeof ".tmp");
    g.out = fopen(temp, "wx");
    if (!g.out) {
        fprintf(stderr, "%s: 无法创建临时文件: %s\n", temp, strerror(errno));
        free(temp);
        return 1;
    }

    bool ok = generate(&g, program);
    bool write_failed = ferror(g.out) != 0;
    if (fclose(g.out) != 0 || write_failed) {
        fprintf(stderr, "%s: 写入汇编失败\n", ys_path);
        ok = false;
    }
    if (ok)
        ok = replace_output(temp, ys_path);
    if (!ok)
        remove(temp);
    free(temp);
    free(g.symbols);
    return ok ? 0 : 1;
}
