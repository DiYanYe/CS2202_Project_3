/* symtab.h — 作用域与名字解析表（前端内部使用）
 *
 * 作用域是栈式的：全局作用域在栈底；进入函数、进入嵌套块各压一层。
 * 名字查找从最内层向外层进行，找到第一个即停止（遮蔽规则）。
 * 同一层内不许重名：symtab_declare 发现重名返回 NULL，不插入。
 */
#ifndef MINIC_SYMTAB_H
#define MINIC_SYMTAB_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    SYM_VAR,     /* 变量（全局或局部） */
    SYM_PARAM,   /* 函数形参 */
    SYM_ARRAY,   /* 全局数组 */
    SYM_FUNC     /* 函数 */
} SymKind;

typedef struct {
    char *name;         /* 表内自己的一份副本（NUL 结尾） */
    SymKind kind;
    unsigned id;        /* 与 AST 节点上的 id 一致 */
    size_t array_length; /* 仅 SYM_ARRAY 使用 */
    int param_count;    /* 仅 SYM_FUNC 有意义 */
    unsigned line, col; /* 声明位置，报错用 */
    bool initializing;  /* 局部变量的初值表达式正在解析中 */
} Symbol;

typedef struct Symtab Symtab;

Symtab *symtab_new(void);       /* 创建并带一个全局作用域 */
void symtab_free(Symtab *st);

void symtab_enter_scope(Symtab *st);
void symtab_leave_scope(Symtab *st);

/* 在当前最内层作用域声明。重名（同一层已存在）返回 NULL；成功返回符号指针。 */
Symbol *symtab_declare(Symtab *st, const char *name, size_t len, SymKind kind,
                       unsigned id, int param_count, unsigned line, unsigned col);

/* 从最内层向外层查找；找不到返回 NULL。 */
Symbol *symtab_lookup(Symtab *st, const char *name, size_t len);

/* 只在全局作用域查找（给 main 检查、顶层重名检查用）。 */
Symbol *symtab_lookup_global(Symtab *st, const char *name, size_t len);

#endif /* MINIC_SYMTAB_H */
//（注：内容由AI生成）
