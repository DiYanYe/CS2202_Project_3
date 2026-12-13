#ifndef MINIC_H
#define MINIC_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// A 和 B 先约定这棵树。例：RETURN 的 left 指向 ADD，ADD 的左右孩子是 3 和 4。
typedef enum { NUM, VAR, NEG, ADD, SUB, DECL, ASSIGN, RETURN } Kind;
typedef struct Node Node;
struct Node {
    Kind kind;
    Node *left, *right;  // 表达式的孩子。声明、赋值和 return 只用 left
    Node *next;          // 按源码顺序连接语句
    int64_t value;       // NUM 的整数值
    const char *name;    // 变量名
    int slot;            // 第几个局部变量，从 1 开始
    bool is_long;        // 该表达式按 64 位 long 还是 32 位 int 计算
};

typedef struct {
    Node *first;
    int locals;
} Program;

// 教学版一次只编译一个文件，语法树在本次编译期间有效。
Program parse(void);
void dump_tree(const Node *node, int indent);
void generate(FILE *out, Program program);

#endif
