# MiniC → Y86-64 开发分工

共用 [spec.md](spec.md)、[ast.h](中间层/ast.h)、[frontend.h](中间层/frontend.h)、[codegen.h](中间层/codegen.h)。A 构建并释放 AST，B 只读遍历 AST，C 通过 `./minicc` 测试五种模式。

## A · 前端、命令行与构建（规格第 1、3 节）

| 文件 | 负责内容 |
|---|---|
| `src/main.c` | 检查路径，将 `-O0`（默认）、`-O1`、`--opt=mul`、`--opt=loop`、`--opt=cmov` 映射到 `CodegenOptions`。解析成功后调用 `y86_generate`，无论生成是否成功都调用 `ast_free`。 |
| `src/frontend/frontend.c` | 实现 `minic_parse`，读取源码，串联词法、语法和语义检查。出错时报告文件、行列和原因，清理资源并返回 `NULL`。 |
| `src/frontend/lexer.c`、`src/frontend/lexer.h` | 定义 Token，识别标识符、关键字、整数及后缀、运算符和注释，记录位置与字面量位宽。 |
| `src/frontend/parser.c` | 递归下降解析声明、函数、语句和表达式，按优先级及源码顺序构造 AST。 |
| `src/frontend/sema.c` | 管理作用域和符号表，分配并绑定 `id`，填写 `bits`、`calc_bits`、形参序号及 `local_count`。折叠全局初值，检查入口、返回、调用、声明和常量下标。 |
| `src/frontend/ast.c`、`src/frontend/internal.h` | 实现节点与列表管理、`ast_dump`、`ast_free`。在私有头文件中声明前端内部接口。 |
| `Makefile`、`tests/test_frontend.c` | 配置 `-I中间层`，编译链接前后端生成 `./minicc`。独立测试语法树、名字绑定、位宽、初值和错误诊断。 |
| `report/frontend.md` | 编写语言规格、前端设计及编译流程。 |

## B · Y86-64 后端与优化（规格第 2、3 节）

| 文件 | 负责内容 |
|---|---|
| `src/backend/codegen.c`、`src/backend/internal.h` | 实现 `y86_generate`，定义后端内部接口。选项为 `NULL` 时按 `-O0` 处理。生成入口、函数和全局数据，成功后写入 `.ys`，失败时报告原因并保留原文件。 |
| `src/backend/layout.c` | 按 `id` 分配标签、参数、局部变量和临时槽。全局数据按 8 字节对齐，栈顶设为 `0x2000`，检查代码、数据和最大栈用量不超过 8192 字节。 |
| `src/backend/call.c` | 实现函数序言与统一出口、寄存器保存恢复、嵌套调用和栈回收。实参从左到右求值，前四个走寄存器，其余逆序压栈，结果放入 `%rax`。 |
| `src/backend/expr.c` | 实现变量和数组寻址、32/64 位运算、回绕与符号扩展、通用乘法、比较和逻辑短路。 |
| `src/backend/stmt.c` | 生成声明初始化、赋值、块、`if/else`、`while`、调用语句和提前返回。数组赋值先保存目标地址，再计算右值。 |
| `src/backend/opt.c` | 分别实现 `opt_mul` 常数乘法、`opt_loop` 循环布局、`opt_cmov` 条件移动。支持单独开启和 `-O1` 全开。 |
| `tests/test_backend.c` | 手工构造 AST，独立测试汇编生成、传参、栈平衡、寄存器恢复和优化前后的副作用。 |
| `experiments/predictions.csv`、`report/backend.md` | 测量前按基准程序和优化项记录预计节省的周期数及依据。编写调用约定、代码生成和优化原理。 |

## C · 差分测试、性能实验与整合（规格第 4 节）

| 文件 | 负责内容 |
|---|---|
| `tests/valid/*.c`、`tests/invalid/*.c`、`tests/order/*` | 编写正常、边界和非法用例。对依赖 MiniC 求值顺序的程序单独保存手算返回值和全局状态。 |
| `tests/generate.py` | 随机生成可终止、下标合法、规模受控的程序，排除依赖 C 未指定求值顺序的写法，保存种子和源码。 |
| `tests/reference.py` | 为每个程序生成 `harness.c`，重命名入口，用 `gcc -fwrapv` 获取完整 64 位返回值、全局标量和数组各元素的最终值。 |
| `tests/simulator.py` | 调用 `yas`、`yis`、`psim -t`。从 `.yo` 读取标签和初值，用 `yis` 的变化记录还原最终状态，检查停机、栈、寄存器及流水线一致性。 |
| `tests/run.py` | 对五种模式逐项比对结果。非法输入检查退出码、诊断及原输出文件是否保留。记录失败和超限用例。 |
| `experiments/benchmarks/*.c`、`experiments/run.sh` | 编写能分别触发三项优化的基准程序，交给 B 预测。脚本从项目根目录一键运行正确性检查和性能实验。 |
| `experiments/measure.py` | 读取 B 的预测和 `psim` 末行的周期数、指令数、CPI，以 `-O0` 为基线计算节省周期数和加速比，生成 `experiments/results.csv`。 |
| `experiments/isa.sh`、`report/experiments.md` | 对 3 个程序生成 Y86-64 与 `gcc -O2` 的 x86-64 汇编，分析指令集差异。撰写正确性验证、预测与实测偏差。 |
| `README.md`、`report.pdf`、`slides.pdf` | 写明环境、构建、测试和复现命令，汇总三人的报告与答辩材料。 |
