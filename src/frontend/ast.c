/* ast.c — AST 调试输出：把语法树按缩进画出来
 *
 * 格式对应 spec 3.2 的例子，例如 return 1 + 2 * 3;
 *
 *   RETURN
 *   └── BINOP + (i32)
 *       ├── NUM 1 (i32)
 *       └── BINOP * (i32)
 *           ├── NUM 2 (i32)
 *           └── NUM 3 (i32)
 */
#include "frontend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *op_str(AstOp op)
{
    switch (op) {
    case AST_OP_ADD:     return "+";
    case AST_OP_SUB:     return "-";
    case AST_OP_MUL:     return "*";
    case AST_OP_BIT_AND: return "&";
    case AST_OP_BIT_OR:  return "|";
    case AST_OP_BIT_XOR: return "^";
    case AST_OP_BIT_NOT: return "~";
    case AST_OP_NOT:     return "!";
    case AST_OP_LT:      return "<";
    case AST_OP_LE:      return "<=";
    case AST_OP_GT:      return ">";
    case AST_OP_GE:      return ">=";
    case AST_OP_EQ:      return "==";
    case AST_OP_NE:      return "!=";
    case AST_OP_AND:     return "&&";
    case AST_OP_OR:      return "||";
    }
    return "?";
}

static void print_label(const Ast *n, FILE *out)
{
    switch (n->kind) {
    case AST_PROGRAM:
        fputs("PROGRAM", out);
        break;
    case AST_FUNC:
        fprintf(out, "FUNC %s (id=%u, 形参=%zu, 局部声明=%zu)",
                n->func.name, n->func.id, n->func.param_count, n->func.local_count);
        break;
    case AST_PARAM:
        fprintf(out, "PARAM %s #%zu (id=%u)", n->param.name, n->param.position, n->param.id);
        break;
    case AST_DECL:
        fprintf(out, "DECL %s (id=%u, %s)", n->decl.name, n->decl.id,
                n->decl.is_global ? "global" : "local");
        break;
    case AST_ARRAY_DECL:
        fprintf(out, "ARRAY %s[%zu] (id=%u)", n->array_decl.name, n->array_decl.length,
                n->array_decl.id);
        break;
    case AST_BLOCK:
        fputs("BLOCK", out);
        break;
    case AST_ASSIGN:
        fputs("ASSIGN", out);
        break;
    case AST_RETURN:
        fputs("RETURN", out);
        break;
    case AST_IF:
        fputs("IF", out);
        break;
    case AST_WHILE:
        fputs("WHILE", out);
        break;
    case AST_CALL:
        fprintf(out, "CALL func-id=%u (%zu 个实参)", n->call.id, n->call.arg_count);
        break;
    case AST_VAR:
        fprintf(out, "VAR id=%u (i64)", n->id);
        break;
    case AST_ARRAY_REF:
        fprintf(out, "ARRAY_REF arr-id=%u (i64)", n->array_ref.id);
        break;
    case AST_NUM:
        fprintf(out, "NUM %lld (i%u)", (long long)n->number, n->bits);
        break;
    case AST_UNARY:
        if (n->calc_bits == n->bits)
            fprintf(out, "UNARY %s (i%u)", op_str(n->unary.op), n->bits);
        else
            fprintf(out, "UNARY %s (calc i%u -> i%u)", op_str(n->unary.op),
                    n->calc_bits, n->bits);
        break;
    case AST_BINOP:
        if (n->calc_bits == n->bits)
            fprintf(out, "BINOP %s (i%u)", op_str(n->binary.op), n->bits);
        else
            fprintf(out, "BINOP %s (calc i%u -> i%u)", op_str(n->binary.op),
                    n->calc_bits, n->bits);
        break;
    }
}

static void print_tree(const Ast *n, FILE *out, const char *prefix, bool has_conn, bool is_last);

static char *child_prefix(const char *prefix, bool has_conn, bool is_last)
{
    const char *extra = "";
    size_t elen = 0;
    if (has_conn) {
        if (is_last) {
            extra = "    ";
            elen = 4;
        } else {
            extra = "│   "; /* UTF-8 的 │ 占 3 字节，共 6 字节 */
            elen = 6;
        }
    }
    size_t plen = strlen(prefix);
    char *s = malloc(plen + elen + 1);
    if (!s) {
        fprintf(stderr, "内存不足\n");
        exit(1);
    }
    memcpy(s, prefix, plen);
    memcpy(s + plen, extra, elen);
    s[plen + elen] = '\0';
    return s;
}

static void print_children(const Ast *n, FILE *out, const char *cp)
{
    switch (n->kind) {
    case AST_PROGRAM:
    case AST_BLOCK:
        for (size_t i = 0; i < n->list.count; i++)
            print_tree(n->list.items[i], out, cp, true, i + 1 == n->list.count);
        break;

    case AST_FUNC:
        for (size_t i = 0; i < n->func.param_count; i++)
            print_tree(n->func.params[i], out, cp, true, false);
        print_tree(n->func.body, out, cp, true, true);
        break;

    case AST_DECL:
        if (n->decl.init)
            print_tree(n->decl.init, out, cp, true, true);
        break;

    case AST_ASSIGN:
        print_tree(n->assign.lhs, out, cp, true, false);
        print_tree(n->assign.rhs, out, cp, true, true);
        break;

    case AST_RETURN:
        print_tree(n->value, out, cp, true, true);
        break;

    case AST_IF:
        print_tree(n->if_stmt.cond, out, cp, true, false);
        print_tree(n->if_stmt.then_branch, out, cp, true, n->if_stmt.else_branch == NULL);
        if (n->if_stmt.else_branch)
            print_tree(n->if_stmt.else_branch, out, cp, true, true);
        break;

    case AST_WHILE:
        print_tree(n->while_stmt.cond, out, cp, true, false);
        print_tree(n->while_stmt.body, out, cp, true, true);
        break;

    case AST_CALL:
        for (size_t i = 0; i < n->call.arg_count; i++)
            print_tree(n->call.args[i], out, cp, true, i + 1 == n->call.arg_count);
        break;

    case AST_ARRAY_REF:
        print_tree(n->array_ref.index, out, cp, true, true);
        break;

    case AST_UNARY:
        print_tree(n->unary.operand, out, cp, true, true);
        break;

    case AST_BINOP:
        print_tree(n->binary.left, out, cp, true, false);
        print_tree(n->binary.right, out, cp, true, true);
        break;

    default:
        break;
    }
}

static void print_tree(const Ast *n, FILE *out, const char *prefix, bool has_conn, bool is_last)
{
    if (!n)
        return;
    if (has_conn) {
        fputs(prefix, out);
        fputs(is_last ? "└── " : "├── ", out);
    }
    print_label(n, out);
    fputc('\n', out);

    char *cp = child_prefix(prefix, has_conn, is_last);
    print_children(n, out, cp);
    free(cp);
}

void ast_dump(const Ast *root)
{
    if (!root)
        return;
    print_tree(root, stdout, "", false, true);
}
//（注：内容由AI生成）
