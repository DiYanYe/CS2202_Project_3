# MiniC 开发规范

**主分支为 `main`。** 功能以 [spec.md](spec.md) 为准，文件分工见 [TASKS.md](TASKS.md)。

## 修改范围

| 负责人 | 可直接修改 |
|---|---|
| A · 前端 | `src/main.c`、`src/frontend/`、`Makefile`、`tests/test_frontend.c`、`report/frontend.md` |
| B · 后端 | `src/backend/`、`tests/test_backend.c`、`experiments/predictions.csv`、`report/backend.md` |
| C · 测试与整合 | `tests/`、`experiments/` 中除上述文件外的内容，以及 `report/experiments.md`、`README.md`、`report.pdf`、`slides.pdf` |

- 跨模块修改先与负责人确认。`spec.md`、`中间层/`、`TASKS.md`、`AGENTS.md`、`.gitignore` 由三人共同确认。接口变化同步更新调用方和测试。
- `docs/` 和 `archlab-handout/` 仅供本地参考。不提交课程资料、编译产物、临时文件或密钥。

## Git 流程

每个任务从最新的 `origin/main` 新建分支。以下以 A 开发词法分析器为例，按任务替换分支名和文件名。逐条执行，报错先停。

```bash
git status -sb                         # 先确认没有未处理的改动
git fetch origin
git switch --no-track -c codex/a-lexer origin/main

# 完成修改并测试后
git add -- src/frontend/lexer.c src/frontend/lexer.h
git diff --cached                      # 核对本次提交，按 q 退出
git diff --cached --check
git commit -m "feat(frontend): 识别整数后缀"
git push -u origin HEAD
```

- 继续原任务用 `git switch codex/a-lexer`，再次提交后用 `git push`。误暂存用 `git restore --staged -- 文件路径`，保留文件内容。
- 在 GitHub 向 `main` 发起 PR，写明改动和测试结果。至少一位队友复核后用 **Create a merge commit** 合并。禁止直接推送到 `main`、强推或改写共享历史。
- 同步主分支时，在干净的任务分支执行 `git fetch origin`、`git merge --no-edit origin/main`。冲突时与负责人核对，解决后逐个暂存、测试、`git commit --no-edit`、`git push`。不确定时用 `git merge --abort` 取消本次合并。

## 验证与 AI 协作

- 使用 C11，修复缺陷补回归用例。构建和测试入口就绪后运行 `make`、`python3 tests/run.py`，按 [规格第 4 节](spec.md#results) 验证五种模式。未验证项如实说明。
- 性能实验由 B 先记录预测，C 再运行 `bash experiments/run.sh`。保留原始数据、随机种子和失败用例。
- AI 仅修改任务相关文件，保留已有改动。未经授权不切分支、暂存、提交、推送或合并。组员保存关键提示词和验证记录。
