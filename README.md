# MiniC → Y86-64

项目按 [MiniC 规格](spec.md) 实现，接口和分工见 [TASKS.md](TASKS.md)。下列命令均从项目根目录运行。

## 环境与构建

使用 Linux x86-64、Python 3.8 或更新版本、Bash、Make、GCC。Python 工具只依赖标准库。GCC 参考程序要求 32 位 `int` 和 64 位 `long`。

使用课程提供的 Archlab 工具。脚本先从 `PATH` 查找 `yas`、`yis`、`psim`，再查找项目根目录下的 `archlab-handout/sim/{misc,pipe}`。若只拿到源码，按课程材料解压两层归档，安装 flex、bison、libfl-dev 后构建命令行版。

```bash
make -C archlab-handout/sim/misc CFLAGS='-Wall -O1 -g -fcommon' LCFLAGS='-O1 -fcommon'
make -C archlab-handout/sim/pipe psim GUIMODE= TKLIBS= TKINC= CFLAGS='-Wall -O2 -fcommon'
python3 tests/run.py --self-test
```

自测使用 GCC、手算结果、规格中的手写汇编和测试数据，可在编译器交付前运行。它只验证测试工具。A、B 的构建入口及编译器就绪后，用以下命令构建并运行差分测试。

```bash
make
./minicc -O0 tests/valid/sum_to.c -o /tmp/sum_to.ys
python3 tests/run.py
```

## 差分测试

默认执行 26 个合法、29 个非法、5 个求值顺序和 100 个随机用例，覆盖 `-O0`、`--opt=mul`、`--opt=loop`、`--opt=cmov`、`-O1`，共 800 条模式记录。每次运行独立生成汇编。模拟器上限为 1,000,000 条指令，每个子进程超时为 10 秒。失败、超限和缺少依赖均返回非零状态。

```bash
python3 tests/run.py --random 0
python3 tests/run.py --random 1000 --seed 2202
python3 tests/run.py --case tests/valid/overflow.c --mode=-O1
python3 tests/run.py --case tests/order/stack.c --mode=--opt=mul
python3 tests/generate.py --seed 2202 --count 1 --out /tmp/minic-inputs
python3 tests/run.py --case /tmp/minic-inputs/seed_2202.c
```

- `--random N` 从指定种子开始连续生成 N 份程序，默认种子为 2202。复现时优先使用运行目录保存的源码。
- `--case` 单独执行一个文件。按原目录识别 `tests/invalid` 和 `tests/order`，其余输入会用 GCC 编译并在本机执行，请仅使用可信、可终止的输入。
- 合法程序比较 64 位返回值、全局标量和数组各元素，检查栈与被调用者保存寄存器、停机和流水线 ISA 一致性。依赖 MiniC 求值顺序的程序在同名 JSON 内记录手算结果。
- 非法程序分别测试输出文件不存在、已存在两种情况。源码错误检查文件名、正行列号及原因，采用规格 1.10 示例的 `文件:行:列: 原因` 格式。容量不足属于后端错误，只要求给出原因。

测试记录保存在 `artifacts/tests-*/`，可用环境变量 `MINIC_ARTIFACTS` 更改根目录。先看 `results.jsonl` 的输入、种子、模式和错误，再看相应用例目录的源码、`expected.json`、模式目录内的 `actual.json`、汇编、命令与标准输出及错误流。未运行的步骤没有对应文件。临时目录和编译产物不要提交。

## 性能实验

先由 B 阅读 [基准程序](experiments/benchmarks)，在 `experiments/predictions.csv` 中填写测量前预测。C 工具采用以下 CSV 接口，表头为

```csv
program,mode,predicted_saved_cycles,reason
```

| 字段 | 约定 |
|---|---|
| program | 相对项目根目录的完整路径，例如 `experiments/benchmarks/mul.c` |
| mode | 每个程序各填 `--opt=mul`、`--opt=loop`、`--opt=cmov` 三行，可另填 `-O1`。基线 `-O0` 无需预测 |
| predicted_saved_cycles | 相对基线预计节省的整数周期数，可为零或负值 |
| reason | 根据动态执行次数、指令增减、停顿和预测错误说明依据，包含英文逗号的值用双引号包围 |

四个程序共需 12 条单项预测，同一程序和模式只有一行。脚本检查完整性，预测填写时序由组员通过提交记录确认。

```bash
python3 experiments/measure.py --check
bash experiments/run.sh
bash experiments/isa.sh
```

`run.sh` 先检查预测，再构建、执行差分测试，全部通过后开始基准测量。每个基准、每种模式均单独做正确性检查。主表 `experiments/results.csv` 共 20 行数据。每轮保存预测快照、原始模拟器日志、输入和结果表到 `artifacts/bench-*/`，有旧主表时另存为 `previous.csv`。基准失败仍记录该行，整轮结束后返回非零。未测得的数据留空，基线失败时整组不计算节省周期和加速比。

`isa.sh` 要求已有可执行的 `./minicc`，为 mul、loop、mixed 生成 GCC x86-64 汇编和两种 Y86-64 汇编，输出至 `artifacts/isa-*/`。分析及验证记录见 [实验报告](report/experiments.md)。
