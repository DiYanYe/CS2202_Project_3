#ifndef MINIC_FRONTEND_H
#define MINIC_FRONTEND_H

#include "ast.h"

/* 读取 source_name 指定的源文件，完成解析、语义检查和全局初值折叠。
 * 成功时返回 AST_PROGRAM 根节点，整棵树在 ast_free 前有效。
 * 失败时按 spec.md 1.10 向标准错误输出诊断，清理部分结果并返回 NULL。 */
Ast *minic_parse(const char *source_name);

/* 将语法树打印到标准输出，供调试使用。只读，不影响后续代码生成。 */
void ast_dump(const Ast *program);

/* 只对 minic_parse 返回的根节点调用一次。传入 NULL 时无操作。 */
void ast_free(Ast *program);

#endif
