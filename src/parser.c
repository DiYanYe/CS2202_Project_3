#include "lexer.h"
#include <string.h>

// 固定大小的节点池，便于看清节点之间的指针关系，也限制了示例的代码大小。
static Node pool[128];
static int used;
static const char *names[128];
static int locals;

static Node *node(Kind kind, Node *left, Node *right) {
    if (used == 128) error(peek()->line, "teaching limit: 128 AST nodes");
    Node *n = &pool[used++];
    *n = (Node){.kind = kind, .left = left, .right = right};
    return n;
}

static int find_slot(const char *name) {
    for (int i = 0; i < locals; i++)
        if (!strcmp(name, names[i])) return i + 1;
    return 0;
}

static Node *expression(void);

// 一个数、一个变量、带括号的表达式，或者一元正负号。
static Node *unary(void) {
    const Token *t = peek();
    if (take(NUMBER)) {
        Node *n = node(NUM, NULL, NULL);
        n->value = t->value;
        n->is_long = t->is_long;
        return n;
    }
    if (take(IDENT)) {
        Node *n = node(VAR, NULL, NULL);
        n->name = t->text;
        n->slot = find_slot(t->text);
        if (!n->slot) error(t->line, "unknown or uninitialized variable");
        n->is_long = true;
        return n;
    }
    if (take('(')) {
        Node *inside = expression();
        expect(')');
        return inside;
    }
    if (take('+')) return unary();
    if (take('-')) {
        Node *n = node(NEG, unary(), NULL);
        n->is_long = n->left->is_long;
        return n;
    }
    error(t->line, "expected a number, a variable or '('");
}

// 3 + 4 在这里变成 ADD(NUM(3), NUM(4))。循环保证 9-3-2 按 (9-3)-2 解析。
static Node *expression(void) {
    Node *left = unary();
    while (peek()->kind == '+' || peek()->kind == '-') {
        int op = peek()->kind;
        expect(op);
        Node *right = unary();
        left = node(op == '+' ? ADD : SUB, left, right);
        left->is_long = left->left->is_long || right->is_long;
    }
    return left;
}

static Node *statement(void) {
    bool declare = take(KW_LONG);
    const Token *id = expect(IDENT);
    int slot = find_slot(id->text);
    if (declare && slot) error(id->line, "duplicate declaration");
    if (!declare && !slot) error(id->line, "assignment to undeclared variable");
    expect('=');
    Node *value = expression();
    expect(';');
    Node *n = node(declare ? DECL : ASSIGN, value, NULL);
    if (declare) {
        names[locals++] = id->text;
        slot = locals;
    }
    n->slot = slot;
    n->name = id->text;
    return n;
}

// program = long main ( ) { statement* return expression ; }
Program parse(void) {
    used = locals = 0;
    expect(KW_LONG);
    const Token *name = expect(IDENT);
    if (strcmp(name->text, "main")) error(name->line, "expected main");
    expect('(');
    expect(')');
    expect('{');

    Node head = {0};
    Node *tail = &head;
    while (peek()->kind == KW_LONG || peek()->kind == IDENT) {
        tail->next = statement();
        tail = tail->next;
    }
    expect(KW_RETURN);
    tail->next = node(RETURN, expression(), NULL);
    expect(';');
    expect('}');
    expect(0);
    return (Program){head.next, locals};
}

void dump_tree(const Node *n, int indent) {
    static const char *labels[] = {
        "NUM", "VAR", "NEG", "ADD", "SUB", "DECL", "ASSIGN", "RETURN"
    };
    for (; n; n = n->next) {
        printf("%*s%s", indent, "", labels[n->kind]);
        if (n->name) printf(" %s [slot %d]", n->name, n->slot);
        if (n->kind == NUM) printf(" %lld", (long long)n->value);
        putchar('\n');
        dump_tree(n->left, indent + 2);
        dump_tree(n->right, indent + 2);
    }
}
