#ifndef MINIC_Y86_CODEGEN_H
#define MINIC_Y86_CODEGEN_H

#include <stdbool.h>

#include "ast.h"

/* 三个开关相互独立，见 spec.md 2.11 和 3.4。 */
typedef struct {
    bool opt_mul;   /* 常数乘法改用加减序列 */
    bool opt_loop;  /* 循环尾部判断，条件成立时跳回循环体 */
    bool opt_cmov;  /* 用条件移动生成比较结果 */
} CodegenOptions;

/* 把前端建好的语法树翻译成 Y86-64 汇编。
 *
 * program      指向整棵树的根节点 AST_PROGRAM。后端只读，调用方管理内存。
 * source_name  源文件名，仅用于报错。后端直接读树，不打开源文件。
 * ys_path      汇编输出路径。成功时会替换同名文件，请与源文件分开。
 * options      只读，仅在本次调用期间使用。NULL 或全零表示 -O0。
 *
 * 返回 0 表示生成成功。失败时返回非零值，向标准错误输出原因，保留原输出文件。
 * 例如 CodegenOptions opts = { .opt_loop = true };
 *      int status = y86_generate(program, "input.c", "output.ys", &opts);
 */
int y86_generate(const Ast *program, const char *source_name, const char *ys_path,
                 const CodegenOptions *options);

#endif
