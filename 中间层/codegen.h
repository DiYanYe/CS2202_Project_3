#ifndef MINIC_Y86_CODEGEN_H
#define MINIC_Y86_CODEGEN_H

#include "ast.h"

/* 把前端建好的语法树翻译成 Y86-64 汇编。实现见 后端/codegen.c。
 *
 * program      指向整棵树的根节点 AST_PROGRAM。后端只读，调用方管理内存。
 * source_name  源文件名，仅用于报错。后端直接读树，不打开源文件。
 * ys_path      汇编输出路径。成功时会替换同名文件，请与源文件分开。
 *
 * 返回 0 表示生成成功。失败时返回非零值，向标准错误输出原因，保留原输出文件。
 * 例如 int status = y86_generate(&program, "input.c", "output.ys");
 */
int y86_generate(const Ast *program, const char *source_name, const char *ys_path);

#endif
