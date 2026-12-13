# 用 C 写一个能看见每一步的 MiniC 编译器

第一轮联调只追踪一行代码。打开 [tests/add.c](tests/add.c)，它就是流程图里的 `long main() { return 3 + 4; }`。小组自己写的部分到输出 `.ys` 为止。之后由课程工具汇编、模拟和测量。

## 先看编译器读到了什么

在 Ubuntu 终端进入解压后的 `minic-starter` 目录。安装了 GCC 和 Make 就可以执行下面这组命令。

```bash
make
./minicc --tokens tests/add.c
./minicc --ast tests/add.c
./minicc -O0 tests/add.c -o add.ys
cat add.ys
```

`make` 用 GCC 把组员编写的 C 文件构建成可执行程序 `minicc`。接着由 `minicc` 读取待翻译的 `tests/add.c`，生成目标机器的汇编。等到验证时，GCC 还会独立编译一次待测程序来计算参考答案。

| 组员 | 从这里读起 | 可以独立检查什么 |
|---|---|---|
| A · 前端 | [lexer.c](src/lexer.c) 的 `tokenize`，再看 [parser.c](src/parser.c) 的 `expression` 和 `parse` | 词的顺序、括号和减法的结合顺序 |
| A 与 B | [minic.h](src/minic.h) 的 `Node` 和 `Program` | 一个节点里有哪些信息，左右孩子是谁 |
| B · 后端 | [codegen.c](src/codegen.c) 的 `expr` 和 `generate` | 栈是否恢复、运算顺序和返回寄存器是否正确 |
| C · 验证 | [check.py](tests/check.py) 和 [harness.c](tests/harness.c) | 用同一份输入比较 GCC 和 yis，再核对 psim |

### 1. A 把字符分成词，再把词组成树

`--tokens` 会显示下面这些词。竖线只是显示用的分隔符。

```text
long | main | ( | ) | { | return | 3 | + | 4 | ; | }
```

`parse` 按顺序检查 `long main() {`，遇到 `return` 后调用 `expression`。函数先读出数字 3，看到加号后再读 4，用两个节点的地址构造一个 `ADD` 节点。最后 `RETURN` 节点指向这个和。运行 `--ast` 就能看到树的层次。

```text
RETURN
  ADD
    NUM 3
    NUM 4
```

可以把 `Node *left` 理解成“左边那棵小树的位置”。对于 `3 + (9 - 5)`，右孩子本身又是一棵减法树，所以同样的结构也能表示带括号的表达式。

### 2. B 从树生成汇编

后端约定每次 `expr` 执行完，结果都在 `%rax`，栈顶位置保持不变。编译器在这里做的事是向文件打印指令。真正的加法要等模拟器执行这些指令时才发生。

| 输出的汇编 | 执行后的状态 |
|---|---|
| `irmovq $3, %rax` | 左边的 3 在 `%rax` |
| `pushq %rax` | 把 3 暂存到栈上，腾出 `%rax` |
| `irmovq $4, %rax` | 右边的 4 在 `%rax` |
| `popq %rcx` | 取回左边的 3，放到 `%rcx` |
| `addq %rcx, %rax` | `%rax` 里得到 7 |

对照完整的 `add.ys` 还能看到另外三段代码。

- `call main` 前先初始化栈指针，返回后 `halt` 停机。
- `main` 入口保存旧的 `%rbp`，为局部变量留空间。第一个 `long` 放在 `-8(%rbp)`，第二个放在 `-16(%rbp)`。退出时恢复 `%rsp` 和 `%rbp`，用 `ret` 返回。
- `3` 和 `4` 都是普通的 `int` 常量。加法后还有五条指令保留 32 位结果并按符号扩展。试着把它们改成 `3L` 和 `4L`，重新生成一份汇编，观察差别。用两个 `long` 计算时不需要这一步。

### 3. C 对照 GCC，检查流水线

在 Linux x86-64 上使用 Python 3 运行测试。若课程工具已经在 PATH 中，直接运行 `make test`。否则把下面的路径换成你自己的 `sim` 目录。

```bash
make test SIM="$HOME/p1/archlab-handout/sim"
```

若想一步一步看，可以在配置好 PATH 后分别运行以下命令。

```bash
yas add.ys
yis add.yo
psim -v 1 -t add.yo

gcc -fwrapv -Dmain=minic_main -c tests/add.c -o add.o
gcc tests/harness.c add.o -o add_ref
./add_ref
```

- `yis` 应正常停机，`%rax` 右侧为十六进制的 7。零值时可能看不到这行，因为寄存器初始就是 0。负数要把 64 位补码转成有符号整数。
- GCC 路径把原来的 `main` 改名为 `minic_main`，再用包装器打印完整的 `long`。这里也应输出 7。用 shell 的退出码会丢掉高位。
- `psim` 应报告 `ISA Check Succeeds`。这项检查核对两种模拟器的执行结果。与 GCC 比较才能知道翻译前后算出的数是否一致。

## 做一次小组练习

将下面的内容保存为 `tests/order.c`，先各自预测结果，再查看树和汇编，最后运行 `make test`。脚本会自动找到新增的测试文件。

```c
long main() {
    long a = 10;
    long b = 4;
    return a - (b - 1);
}
```

预期为 7。去掉小括号，结果应为 5。若两次相同，先用 `--ast` 检查括号有没有改变树，再看后端是否先保留左操作数，并按“左减右”生成指令。

## 这版语言的边界

只接受一个 `long main()`。函数体是若干带初值的局部 `long` 声明或赋值，最后一条语句必须是 `return`。支持十进制整数、可选的 `L` 后缀、变量、括号、一元正负号、加减法、两种 C 注释。整数运算按 Linux x86-64 上的 32 位 `int` 和 64 位 `long` 与 GCC 的 `-fwrapv` 对照。

为了方便初学者逐个节点调试，这一版使用固定容量，限制为 64 KiB 源文件、1023 个词、每个词最多 63 字节、128 个语法树节点。只支持 `-O0`。尚未实现完整的 C 关键字检查、乘法、位运算、比较与短路逻辑、分支循环、全局变量与数组、带参数函数、随机测试和优化实验。

下一次建议先做 `2 + 3 * 4`。A 在 `unary` 和 `expression` 之间加一层解析乘法，确认树形为 `ADD(2, MUL(3, 4))`。B 设计一段用 Y86-64 加法、按位与和跳转实现的乘法代码。C 先写期望值为 14 和 20 的两组用例，第二组给加法加上括号，然后补上乘零和负数用例。
