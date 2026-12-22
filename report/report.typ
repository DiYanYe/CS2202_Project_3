// 从仓库根目录执行 typst compile report/report.typ report.pdf
// Typst 0.13.7；中文字体 Microsoft YaHei，等宽字体 Consolas。
#set document(title: "面向流水线的 MiniC → Y86-64 编译器", author: ("邹光磊", "赵振崴", "叶帝延"))
#let ink = rgb("162f49")
#let teal = rgb("006e71")
#let gray = rgb("506579")
#let rule = rgb("c9d6de")
#let tint = rgb("f1f6f8")
#let orange = rgb("a34b16")
#let sans = ("Calibri", "Microsoft YaHei", "Segoe UI Symbol")
#let fixed = ("Consolas", "Microsoft YaHei", "Segoe UI Symbol")
#set text(lang: "zh", font: sans, size: 11pt, top-edge: "ascender", bottom-edge: "descender", fill: ink)
#set par(leading: .82em, spacing: .88em, justify: true)
#set page(paper: "a4", margin: (x: 21mm, top: 23mm, bottom: 22mm),
  header: context {
    set text(size: 9pt, fill: gray)
    [#text(fill: teal, weight: "bold")[CS2202   /   PROJECT 3] #h(1fr) P1　·　MiniC → Y86-64]
    v(4pt)
    line(length:100%, stroke:.6pt + rule)
  },
  footer: context {
    line(length:100%, stroke:.6pt + rule)
    v(4pt)
    set text(size:9pt, fill:gray)
    [计算机系统　/　课程项目报告 #h(1fr) #text(weight:"bold", fill:ink)[#counter(page).display("1")]　/　#counter(page).final().first()]
  })
#show raw: set text(font: fixed, size:1.12em)
#show raw.where(block:true): it => block(width:100%, fill:tint, stroke:(left:2pt+teal), inset:(x:10pt,y:8pt), radius:1.5pt)[
  #set par(leading: .6em, justify: false)
  #set text(size:if it.text.split("\n").any(l => l.len() > 82) {8.5pt} else {9.6pt})
  #it
]
#show heading.where(level:1): it => block(above:0pt,below:11pt)[#text(size:20pt,weight:"bold",fill:ink)[#it.body]]
#show heading.where(level:2): it => block(above:15pt,below:6pt)[#text(size:13pt,weight:"bold",fill:teal)[#it.body]]
#let a = "邹光磊"
#let b = "赵振崴"
#let c = "叶帝延"
// 将各项对应的 #todo 替换为核实后的文字。未确认项保留此标记。
#let todo = text(fill:orange,weight:"bold")[待填写]
#let labelrow(section, author) = {
  block(above:0pt,below:6pt)[#text(9.5pt,fill:teal,weight:"bold",tracking:.55pt)[#section] #h(1fr) #text(size:9pt,fill:gray)[主笔　#author]]
}
#let chapter(section, author, title) = {
  pagebreak()
  labelrow(section, author)
  heading(level:1,title)
}
#let continued(section, author, title) = {
  pagebreak()
  labelrow(section, author)
  block(above:0pt,below:11pt)[#text(size:18pt,weight:"bold")[#title]]
}
#let small(body) = block(above:6pt,below:7pt)[
  #set text(size:9.2pt, fill:gray)
  #set par(leading:.68em)
  #body
]
#let note(body) = block(width:100%, fill:rgb("eaf5f3"),inset:(x:11pt,y:9pt))[
  #set par(leading:.7em)
  #text(size:10pt,fill:rgb("124d53"))[#body]
]
#let cap(kind, name) = {
  let count = counter("caption-" + kind)
  count.step()
  block(above:12pt,below:6pt)[#text(10pt,weight:"bold",fill:teal)[#kind #context count.display("1")]#h(9pt)#text(10pt,weight:"bold")[#name]]
}
#let tab(name, widths, size:9.7pt, pad:6pt, aligns:auto, ..cells) = {
  cap("表",name)
  set text(size:size)
  set par(leading:.66em, justify:false)
  let data=cells.pos()
  table(columns:widths,inset:(x:5pt,y:pad),align:aligns,stroke:(x:none,y:.4pt+rule),
    fill:(_,y)=>if y==0 {ink} else if calc.even(y) {tint},
    table.header(..data.slice(0,widths.len()).map(x=>text(fill:white,weight:"bold",x))),
    ..data.slice(widths.len()))
}
#let prompt(title, ..items) = {
  block(above:11pt,below:4pt)[#text(size:12pt,fill:teal,weight:"bold")[#title]]
  set par(leading:.63em,justify:false)
  set text(size:10pt)
  grid(columns:(62pt,1fr), inset:(x:5pt,y:5pt),fill:(x,y)=>if y==1 {rgb("eaf5f3")},
    ..items.pos().enumerate().map(((j,v))=>if calc.even(j){text(fill:gray,weight:"bold",v)}else{v}))
}

// 贡献声明须位于第一页。
#v(8pt)
#text(size:11pt, tracking:1pt, fill:teal,weight:"bold")[CS2202　/　课程项目三]
#v(9pt)
#text(size:27pt,weight:"bold")[面向流水线的 MiniC 编译器]
#v(4pt)
#text(size:17pt, fill:teal)[MiniC → Y86-64]
#v(15pt)
#line(length:100%,stroke:1.7pt+teal)
#v(7pt)
= 贡献声明
本组按前端、后端、测试与实验分工。各成员的工作见表 1，章节首页另列主笔。分工依据 `TASKS.md`、项目提交记录及三份技术原稿整理。

#tab([成员分工与具体成果], (19%,21%,1fr,14%),size:9.8pt,pad:10pt,
  [成员 / 学号],[负责部分],[具体工作],[贡献比例],
  [*邹光磊* \ 2510074],[前端、命令行与构建],[实现词法分析、递归下降解析、名字绑定、位宽检查和语法树管理。接入五种编译模式，编写前端测试与前端章节。],[#todo],
  [*赵振崴* \ 2510067],[后端、流水线优化与预测],[编写早期原型与规格，实现调用约定、内存布局、指令生成与三项优化。编写后端测试、预测表及后端章节。],[#todo],
  [*叶帝延* \ 2510055],[正确性验证、实验与整合],[构建差分测试与随机生成器，复核预测、流水线跟踪和指令集差异。修复测试警告，撰写实验章节并整合报告。],[#todo],
)
#v(9pt)
#text(size:12pt,weight:"bold")[成员确认]
#v(4pt)
三位成员须共同核实上述工作及各自贡献比例。比例合计须为 100%，提交时由每位成员签字或确认。
#v(14pt)
#grid(columns:(1fr,1fr,1fr),column-gutter:15pt,
  ..(a,b,c).map(name=>[
    *#name*　#text(9pt,fill:gray)[签字或确认]
    #v(13pt)
    #todo
    #v(3pt)
    #line(length:100%,stroke:.6pt+rule)
  ]))
#v(1fr)
#small[课程手册第 6 节要求贡献声明置于报告首页。橙色“待填写”标识尚未由团队确认的内容。]

#chapter("项目记录　/　01",c)[项目路线图]
表 2 依据分工文件和开发记录列出计划里程碑。实际日期采用 Git 提交时间（2026 年，UTC+8），表示成果进入仓库的时间。课程手册第 8 节规定整体提交期限为 1 月 4 日。

#tab([里程碑、负责人及交付记录],(20%,12%,14%,18%,36%),size:9.6pt,pad:7pt,
  [计划里程碑],[原定日期],[实际日期],[主导成员],[可核对的成果],
  [确定语言与模块边界],[#todo],[12 月 13 日、21 日],[赵振崴主导原型，团队完善接口],[`0cc9755`、`5b89fd5` 留下原型与规格。`bd1e37f` 替换旧版，`59f3670` 统一规格和共享接口。],
  [验证测试工具与基准],[#todo],[12 月 21 日],[叶帝延],[`34b1dd4` 加入固定输入、随机生成、手算预期和测量脚本。],
  [从 AST 生成目标代码],[#todo],[12 月 21 日],[赵振崴],[`ef66027` 加入后端与三项优化。],
  [接入前端与五模式联调],[#todo],[12 月 22 日],[邹光磊负责入口，叶帝延负责测试],[`d737401` 接入前端并修正下标和非法运算符检查。`ecf9afa`、`9709293` 合入测试及前端。],
  [先预测，再测量与对比汇编],[#todo],[12 月 22 日],[赵振崴预测，叶帝延测量],[14:43 的 `60a2e92` 记录 16 条预测。15:26 的 `2f23ef0` 提交 20 条实测及分析。],
  [补充独立测试与报告],[#todo],[12 月 22 日],[三人分章撰写，叶帝延整合],[`cf31372`、`f870ee2` 补后端测试和报告，`57a4ee2` 补前端报告，`fe41239` 消除测试警告。],
)
#small[现有材料中未查到逐阶段的计划日期，表中原定日期保留待填写标记。]
== 关键决策与调整
*统一栈顶。* 早期示例使用 `0x800`。若生成器与验证器沿用不同的示例地址，即使函数正常返回也会误报。团队按默认模拟内存上界统一采用 `0x2000`，由后端检查空间，由测试器检查栈指针恢复。

*分开验证。* 编译器尚未接通时，测试端先用手写汇编核验状态还原，后端可直接接收手工语法树。联调失败时，可以分别检查语法树、汇编和日志，定位最早出现偏差的环节。

*限定 GCC 的参考范围。* 对依赖左右求值顺序的输入，直接沿用 GCC 的结果可能误判。五个相关用例改用手算预期，同时检查返回值和全局副作用。

#chapter("项目记录　/　02",c)[关键 AI 提示词与验证]
#small[以下七条记录按任务顺序摘自项目 Codex 对话。提示词保留原文，验证与采纳情况依据版本、测试和实验记录整理。]

#prompt([1　规格审阅],
  [目标], [找出前后端与测试工具可能采用不同解释的规则。],
  [提示词原文], [检查一下现有的spec.md和ast.h，有没有什么地方需要完善的？],
  [回答要点], [指出缺少完整的结果判定规则、前端入口和优化参数，并提醒 C 的求值顺序差异。],
  [验证], [对照 `bd1e37f` 版规格、头文件和课程手册第 2 节，检查两个手写汇编示例。],
  [处理结果], [采纳接口与判定建议。旧示例中的 `0x800` 没有沿用为最终栈顶。],
  [经验], [示例能运行只说明这个布局可行。测试器还需要明确哪些地址属于全项目约定。],
)
#prompt([2　统一共享接口],
  [目标], [让前端、后端和命令行共用相同的数据结构和选项。],
  [提示词原文], [那就按照你刚才的建议，完善一下 spec.md、ast.h 和 codegen.h，并新增 frontend.h。],
  [回答要点], [保留 AST 主体，补充声明编号、位宽、释放规则和 `CodegenOptions`，定义前端入口。],
  [验证], [用 C11 编译共享头文件，检查 `minic_parse`、`y86_generate`、`ast_free` 的调用顺序，并用五模式联调核对选项传递。],
  [处理结果], [采纳，见 `59f3670` 和 main.c。],
  [经验], [声明身份和运算位宽要在交接时保留。仅凭变量名称和最终的 `long` 类型无法重建这些信息。],
)
#prompt([3　规划测试],
  [目标], [在编译器尚未接通时确定可以独立验证的部分。],
  [提示词原文], [我负责C部分的内容。阅读工作目录中的材料，完成C部分代码的编写。],
  [回答要点], [建议分阶段开发，先验证 GCC 外壳、模拟器输出解析和 CSV 计算，接入编译器后再测五种模式。],
  [验证], [核对当时的接口和交付状态，以规格第 2.6、2.9 节的手写汇编检验两条模拟路径。],
  [处理结果], [采用分阶段方案。正式统计采用默认的 100 个种子，未把方案中另列的 1000 个随机程序计入结果。],
  [经验], [测试计划中的规模和实际执行数量要分开记录。],
)

#continued("项目记录　/　02",c)[关键 AI 提示词与验证（续）]
#prompt([4　实现测试框架],
  [目标], [落实上一条方案，保存可复现的输入和完整状态。],
  [提示词原文], [Please implement the plan.],
  [回答要点], [生成固定用例、随机程序、模拟器适配和实验脚本，并给出初版验证报告。],
  [验证], [运行 15 项工具自测，复查两轮 GCC 参考输出，并将种子 2202 的源码与 generate.py 对读。],
  [处理结果], [采用测试框架，撤回初稿中“表达式树深度至多 2”的判断。写入值还可包在 `mix` 调用内。],
  [经验], [递归参数只约束生成器内部的一段构造过程。至少要检查一份生成后的完整源码。],
)
#prompt([5　核对预测],
  [目标], [在测量前检查基准、优化模式和推导是否对应。],
  [提示词原文], [接下来进行正式性能实验。将本地 main 同步到最新的 origin/main，创建 codex/c-performance-experiments 分支，检查一下 B 提交的 16 条性能预测是否完整、合理。],
  [回答要点], [逐项核对乘数置位、循环次数及真假分布，再分别汇总单项和组合收益。],
  [验证], [检查预测表的程序与模式组合，对照指令序列手算，并比较正式测量快照与 `60a2e92`。],
  [处理结果], [保留 B 的 16 条预测，实测值从 `psim` 输出独立读取。],
  [经验], [格式检查只能发现部分缺项，组合预测还需要逐一核对。],
)
#prompt([6　解释预测误差与指令集差异],
  [目标], [核实零误差是否能从生成的汇编和流水线事件中得到解释。],
  [提示词原文], [接下来运行 bash experiments/isa.sh，完成三个程序的指令集对比，并根据正式实验结果更新 report/experiments.md，解释一下为什么 16 条预测与实测结果完全一致。],
  [回答要点], [对照三组汇编，按误判、加载后立即使用和返回事件复算周期。],
  [验证], [将六份 Y86-64 汇编与基准文件逐字节比较，重放 20 份目标文件并核对末行统计。],
  [处理结果], [采用本轮逐项解释。简式 `ΔC = ΔI + 2ΔB` 仅用于加载和返回停顿抵消且事件模型成立的比较。],
  [经验], [静态指令条数、动态指令数和执行周期对应不同的问题。],
)

#continued("项目记录　/　02",c)[验证记录与资源声明]
#prompt([7　处理后端独立测试的警告],
  [目标], [查明警告是否意味着手工 AST 缺少有效字段。],
  [提示词原文], [先解释一下后端测试编译警告出现的原因，然后消除后端测试编译警告],
  [回答要点], [定位到 `FUNC` 宏中省略的成员，建议显式填写无参函数的参数表、参数个数和局部变量数。],
  [验证], [检查 Ast 定义，启用 `-Wall -Wextra -Wpedantic` 重编译并执行后端 `--simulate` 测试。],
  [处理结果], [采纳，`fe41239` 只调整测试节点初始化，未改变后端或关闭警告。],
  [经验], [对省略字段先核对 C 初始化语义，再决定是否需要修改程序行为。],
)
== AI 使用声明
本项目使用 OpenAI Codex 辅助审阅规格、整理接口和任务、编写测试与实验脚本、核查预测、分析汇编、处理测试警告、修订技术表述和排版。采用的结论以项目源码、测试输出、模拟器日志及手算结果为依据。

前端个人开发期间的其他 AI 或外部资源记录　#todo

后端个人开发期间的其他 AI 或外部资源记录　#todo
== 课程资料与工具来源
*课程要求。* 《CS2202 Course Project Handout》第 2、6、8 节及《P1 入门指南》分别用于核对技术任务、报告结构、提交要求和开发流程。

*课程知识。* Lec 4-2 解释补码回绕和有符号溢出，Lec 7 介绍流水线与冒险，Lec 13 中的 IA-32 栈帧为调用约定提供参考。

*工具与参数。* 课程 Archlab 提供 `yas`、`yis` 和 `psim`。内存取自 `sim/misc/isa.h`，停顿规则取自 `sim/pipe/pipe-std.hcl`，周期口径取自 `sim/pipe/psim.c`。GCC 提供参考状态及 x86-64 汇编。
#small[项目内部依据包括 `spec.md`、`中间层/` 的共享头文件、`experiments/predictions.csv` 和 `experiments/results.csv`。完整的复现环境与命令见附录 A。]

#chapter("技术报告　/　概览",c)[摘要]
本项目用 C11 实现了一个将 MiniC 源程序编译为 Y86-64 汇编的编译器。前端在语法树中保留声明绑定、操作数顺序和运算位宽。后端通过固定栈帧保护跨调用的值，针对标准 PIPE 实现常数乘法展开、循环布局调整和条件移动。

160 个程序在五种模式下共通过 800 项检查。四个固定基准全开优化后加速 1.0707×～10.7853×。收益最大的 `mul` 从 32798 周期降至 3041 周期，其中常数乘法展开节省 29568 周期，循环布局节省 189 周期。

16 条预测均与实测吻合。对 20 份目标文件的流水线跟踪表明，同一基准各模式的加载相关停顿和返回次数保持不变，周期差可由动态指令数和分支误判次数解释。对于产生布尔值的比较，若为真的比例超过三分之二，条件移动反而可能增加周期。
#v(12pt)
#text(size:15pt,weight:"bold")[正文与附录]
#v(6pt)
#context {
  for item in query(heading.where(level:1)).slice(4) {
    let p=item.location().page()
    block(width:100%,inset:(y:5pt),stroke:(bottom:.4pt+rule))[
      #link(item.location())[#item.body #h(1fr) #text(fill:teal,weight:"bold")[#p]]
    ]
  }
}

#chapter("设计与实现　/　01",a)[第 1 章　项目背景与语言规格]
== 1.1　从源程序到流水线
编译器需要同时保持程序语义并控制执行成本。以 `x * 3` 为例，源语言规定了溢出时的结果，Y86-64 却没有乘法指令。后端可以用循环逐位累加，也可以用两次加法。两种方案的正确性由返回值和全局状态检验，性能由标准 PIPE 完成相同工作所需的总周期衡量。

#cap("图",[编译、汇编和验证流程])
#let stage(name, info) = block(width:100%,fill:tint,inset:(y:8pt,x:2pt))[
  #align(center)[#text(10pt,weight:"bold",fill:teal)[#name] \ #text(9pt)[#info]]
]
#grid(columns:(1fr,18pt,1fr,18pt,1fr,18pt,1fr),align:center+horizon,
  stage("前端","MiniC → AST"),[→],stage("后端","AST → .ys"),[→],stage("汇编器 yas",".ys → .yo"),[→],stage("yis 与 psim","状态和周期"))
#small[实线箭头表示数据流。测试器另从 GCC 或手算结果取得预期状态，与模拟器结果比对。]
== 1.2　语言边界
#tab([MiniC 单文件程序的主要规则（`spec.md` 第 1 节）],(19%,81%),
  [类别], [支持范围与约束],
  [入口与函数], [唯一入口 `long main()`，只由启动代码调用。函数先定义后调用，零个或多个 `long` 参数按值传递，实参与形参数量一致。可提前返回，最外层末句必须为 `return 表达式;`。],
  [变量与数组], [标量、数组元素、形参和返回值均为 64 位有符号 `long`。全局标量默认为 0，可用常量表达式初始化。局部标量必须初始化。只支持长度为正整数字面量的一维全局数组，初始全零。],
  [字面量与回绕], [十进制，除 0 外无前导零。无后缀且不超过 `2147483647` 时为 32 位，更大的数或带 `L`、`l` 的数为 64 位，字面量上限为 `9223372036854775807`。负号单独解析。加减乘和取负按运算位宽回绕。],
  [运算符], [算术 `+ - *`，按位 `& | ^ ~`，比较 `== != < <= > >=`，逻辑 `! && ||`。非零为真，比较与逻辑结果为 32 位的 0 或 1。],
  [语句], [块、局部声明、赋值、函数调用、`if` 与可选的 `else`、`while`、`return`。赋值只作语句。],
  [不支持的写法], [指针、数组传参、局部或多维数组、递归、函数原型、除法、取模、移位、`++`、`--`、复合赋值和 `for` 等。],
)
== 1.3　求值顺序
普通二元运算从左到右执行，实参从左到右各求值一次。逻辑与、或在左侧已决定结果时跳过右侧。数组赋值先确定目标元素，再求右值。若 `next()` 每次把初值为 0 的全局变量加一后返回，`next() - next()` 必得 −1。标准 C 不保证这里的左右求值顺序，第 5 章据此划分参考结果的来源。

#chapter("设计与实现　/　02",a)[第 2 章　前端与语法树]
== 2.1　解析与名字绑定
`lex_file` 过滤空白、行注释和块注释，识别关键字、标识符、数字、运算符和分隔符，并记录行列。`parse_tokens` 采用递归下降法，按优先级分层解析。对 `1 + 2 * 3`，乘法成为加法节点的右子树。语义检查穿插在解析过程中。

符号表按声明顺序为函数、形参和变量分配唯一编号。查找从当前作用域逐层向外进行。参数与函数体最外层属于同一作用域，内层块可以遮蔽外层同名变量。

```c
long main() {
    long x = 3;
    {
        long x = 8;
        x = x + 1;
    }
    return x;
}
```
上例中 `main`、外层 `x`、内层 `x` 的编号依次为 1、2、3。赋值两侧均绑定到 3，退出内层后 `return x` 绑定到 2，结果为 3。前端拒绝同层重名、自身初始化、调用未定义函数和实参数量不匹配等错误。
== 2.2　运算位宽和常量折叠
`calc_bits` 记录运算位宽，`bits` 记录结果位宽。两个 `long` 比较时按 64 位计算，结果是 32 位的 0 或 1。全局标量初值先按表达式位宽折叠，再转换为 64 位。表 4 展示了一个后缀如何改变结果。

#tab([同一加法在不同位宽下的初值],(55%,20%,25%),
  [全局声明], [加法位宽], [最终初值],
  [`long g = 2147483647 + 1;`], [32 位], [−2147483648],
  [`long h = 2147483647L + 1;`], [64 位], [2147483648],
)
对于 `long a[2];`，前端拒绝 `a[-1]` 和 `a[1 + 1]`。改为长度 4 后，后者通过检查，但 `array_ref.index` 仍保留加法树。动态下标由源程序保证合法。
== 2.3　前后端交接
`main.c` 检查模式、输入和输出路径，防止覆盖源文件。`minic_parse` 成功后，`y86_generate` 只读访问 AST，随后由 `ast_free` 释放。联调时可用 `ast_dump` 检查绑定和位宽。`local_count` 记录局部声明数，后端另行预遍历函数体计算所选模式的栈帧。

#chapter("设计与实现　/　03",b)[第 3 章　调用约定与代码生成]
== 3.1　寄存器和栈参数
借鉴 Lec 13 的 IA-32 栈帧，后端保留帧指针和统一出口，将槽宽改为 8 字节。前四个参数走寄存器，小参数调用可省去额外压栈和回收。函数入口仍将其写入固定槽，以保护嵌套调用时的形参值。`%r8`～`%r11` 留给乘法和地址计算。

#tab([MiniC 的 Y86-64 调用约定（`spec.md` 第 2 节、`src/backend/call.c`）],(25%,75%),
  [用途], [位置与责任],
  [第 1～4 个参数], [依次使用 `%rdi`、`%rsi`、`%rdx`、`%rcx`],
  [第 5 个及以后], [调用者逆序压栈，返回后回收。建帧后第 5 个位于 `16(%rbp)`，以后每个递增 8 字节],
  [返回值], [`%rax` 保存完整的 64 位结果],
  [调用者保存], [`%rax`、四个参数寄存器、`%r8`～`%r11` 可被调用覆盖。调用者把仍需使用的值存入临时槽],
  [被调用者保存], [`%rbp`、`%rbx`、`%r12`～`%r14`。当前只改写并显式恢复 `%rbp`],
  [栈指针], [`%rsp` 向低地址增长。返回并回收栈参数后恢复到本次传参前的位置],
)
== 3.2　六参数调用与栈恢复
若 `next()` 从 1 开始依次返回递增值，下面的调用必须让 `check` 按序收到 1～6。每算完一个实参就把 `%rax` 存入临时槽，六次求值全部结束后先压入 6，再压入 5，最后装入前四个寄存器并执行 `call Fcheck`。

```c
return check(next(), next(), next(), next(), next(), next());
```
#tab([`check` 保存旧帧指针并建立新栈帧后的布局],(29%,31%,40%),pad:4pt,
  [相对 `%rbp` 的偏移（字节）], [内容], [由谁放入],
  [+24], [第 6 个参数，值为 6], [调用者先压栈],
  [+16], [第 5 个参数，值为 5], [调用者后压栈],
  [+8], [返回地址], [`call`],
  [0], [调用者的 `%rbp`], [被调用者],
  [−8、−16、−24、−32], [第 1 至 4 个参数的副本], [依次从 `%rdi`、`%rsi`、`%rdx`、`%rcx` 写入],
  [更低地址], [局部变量和临时结果], [被调用者按需分配],
)
每条 `return` 将结果放入 `%rax` 后跳到唯一出口。被调函数用 `rrmovq %rbp, %rsp` 释放固定帧，再用 `popq %rbp` 和 `ret` 返回。调用者给 `%rsp` 加 16，回收两个栈参数。
#small[`internal.h` 定义 `MAX_WORDS = 8192 / 8 = 1024`。形参数超过该值会被拒绝。实际可传数量还受实参暂存、栈参数、代码和数据布局限制。]

#continued("设计与实现　/　03",b)[栈空间、表达式与内存布局]
== 3.3　估算最大栈用量
`cg_frame` 先按所选模式遍历函数体。`cg_stmt` 为局部声明分配槽，`cg_temp` 记录同时占用的临时槽峰值。第二遍才实际写指令。当前无需额外保存槽。下式以字节计。
#note[
*固定帧* = 8 ×（寄存器形参数 + 局部变量数 + 临时槽峰值） \
*栈峰值上界* = 16 + 固定帧 + 各调用点中最大的（额外参数字节数 + 子调用峰值）
]
16 字节包括返回地址和旧帧指针。没有子调用时最后一项为 0。禁止递归、先定义后调用使子调用峰值可预先确定。六参数例中，`main` 用 64 字节，额外参数 16 字节，`check` 用 56 字节，合计 136 字节。六次 `next` 的栈帧不会同时存在。
== 3.4　寻址、运算和控制流
#tab([典型表达式的翻译（`src/backend/expr.c` 与 `stmt.c`）],(29%,71%),pad:4pt,
  [MiniC 写法], [后端怎样处理],
  [`a - f()`], [先保存 `a`，调用 `f` 后把右值放进 `%rcx`，取回左值到 `%rax`，执行 `subq %rcx, %rax`。],
  [`2147483647 + 1`], [先按 32 位回绕，再符号扩展到 64 位，得到 −2147483648。把 `1` 换成 `1L` 就按 64 位计算，得到 2147483648。],
  [`buf[i] = next()`], [先算并保存目标地址，再调用 `next`。这里将变量下标连续翻倍三次得到 `i × 8`，再加数组首地址。],
  [`if (a < b)`], [用 `a - b` 设置条件码，`jge` 跳过真分支。普通条件只需判断是否为零。],
  [`a && b`、`a || b`], [左边已经决定结果时就跳过右边。右边包含函数调用时，同样遵守短路规则。],
)
只有下标根节点为 `AST_NUM` 时才直接使用位移。读取 `a[2]` 可用 `mrmovq 16(%rax), %rax`。读取 `a[1 + 1]` 即使在 `-O1` 下仍求值并翻倍三次，加上基址后以位移 0 读取。

#grid(columns:(1fr,39%),gutter:12pt,align:horizon,[
Y86-64 使用 64 位寄存器。对可能改变高位的 32 位运算，先截取低 32 位，再翻转符号位并减去 2³¹。原符号位为 1 时，相当于减去 2³²，因而 `0x80000000` 得到 −2147483648，后续有符号比较也能正确执行。
],[
```
irmovq $0xffffffff, %r10
andq   %r10, %rax
irmovq $0x80000000, %r10
xorq   %r10, %rax
subq   %r10, %rax
```
])
== 3.5　空间检查
启动代码从地址 0 设置栈顶 `0x2000`，调用 `main` 后停机。全局对象在代码后按 8 字节对齐。默认 `MEM_SIZE = 1 << 13`，代码、填充、数据和最大栈合计不得超过 8192 字节。仅当写入成功后才替换原输出。

#chapter("设计与实现　/　04",b)[第 4 章　流水线优化与周期预测]
== 4.1　比较基线与优化模式
省略模式或指定 `-O0` 时关闭所有优化，`-O1` 同时启用表 8 的三项。三种单项模式便于在相同输入上单独测量每种变换。前端处理、调用约定、短路语义和数组寻址规则在五种模式中相同。

#tab([三个独立优化开关及其影响],(19%,36%,45%),
  [开关], [原来的做法], [优化后的做法],
  [`--opt=mul`], [Y86-64 没有乘法指令。用掩码逐位检查乘数，按位宽循环 32 或 64 次，遇到 1 就累加。], [常数乘法改用翻倍和加法，例如 `x * 3` 算成 `2x + x`。负常数最后取负。展开超过 32 条寄存器指令时保留通用算法。],
  [`--opt=loop`], [循环开头判假退出，每轮结束无条件跳回开头。], [第一次先跳到尾部判断，条件为真才跳回循环体。这样仍能执行零次，后续每轮少一次无条件回跳。],
  [`--opt=cmov`], [当比较结果参与运算时，通过分支选择 0 或 1。], [在减法后用 `irmovq` 准备 0 和 1，再用条件移动选出结果。`irmovq` 保留条件码。只控制分支的比较仍直接跳转。],
)
标准 PIPE 预测条件跳转成立，误判会清除两条错误路径指令。若加载相关与返回停顿保持不变，节省周期可按“减少的动态指令数 + 2 × 减少的误判次数”预测。第 6 章使用实际跟踪检验这一前提。
== 4.2　常数乘法的识别范围与代价
`src/backend/opt.c` 先检查右操作数，再检查左侧。数值节点可包有一层或多层一元正负号，因此 `x * 3`、`x * -3` 和 `4L * x` 都能匹配。`x * (1 + 2)` 需要先折叠加法，函数内的 `x * factor` 需要跨函数常量传播，两者均保留通用乘法。

非零常数按绝对值从最高置位向低位生成加法链。每下降一位翻倍一次，遇 1 再加原值，负数最后取负。乘数为 0 也要先求另一侧的值，以保留函数调用等副作用。
#grid(columns:(38%,1fr),gutter:12pt,align:horizon,[
```
rrmovq %rax, %r10
addq   %rax, %rax
addq   %r10, %rax
```
],[
计算 `3x` 时先复制 `x`，再算 `2x` 和 `2x + x`。通用核心占 64 字节，其中初始化 32、循环体 30、写回 2。每条展开指令占 2 字节，最多展开 32 条。乘以 2³² 恰好能展开，乘以 2³³ 则回退。
])
#note[*预测　`mul` 单开常数乘法可省 29568 周期。* 扣除共同的取值与加 1，基线需要 4 条准备、4 条初始化、64 轮各 7 条固定指令、2 次累加和 1 次写回，共 459 条。展开后为 3 条，另消除两次累加和一次循环退出误判。每次省 (459 − 3) + 3 × 2 = 462 周期，共 64 次。]

#continued("设计与实现　/　04",b)[循环布局、条件移动与组合收益]
== 4.3　让循环的常见路径符合跳转预测
`loop.c` 的 `while (i < n)` 在基线中从循环头判假退出，优化后改为循环尾判真回跳。入口先跳到判断点，初值不满足条件时仍执行零轮。下列片段省略循环体与共同的操作数加载，`%rax` 和 `%rcx` 分别保存 `i` 和 `n`。

#grid(columns:(1fr,1fr),gutter:12pt,[
*基线　循环头判假退出*
```
Lhead:
    subq %rcx, %rax
    jge Lend
    # 循环体
    jmp Lhead
Lend:
```
],[
*优化　循环尾判真回跳*
```
    jmp Lcond
Lbody:
    # 循环体
Lcond:
    subq %rcx, %rax
    jl Lbody
```
])
执行 N 轮时，两版都判断 N + 1 次。基线在前 N 次判假跳转时误判，优化后仅退出时误判。无条件跳转从 N 次减至 1 次。对于这类循环，预计节省 3(N − 1) 周期，64 轮节省 189 周期。通用乘法内部的循环不参与此变换。
== 4.4　比较结果参与算术时用条件移动
`cmov.c` 累加 `(i & 7) < limit`。基线在真路径执行跳转和置 1，假路径执行跳转、置 0 和无条件跳转，还会误判一次。条件移动用三条指令选出 0 或 1，`irmovq` 保留 `subq` 设置的条件码。
#grid(columns:(42%,1fr),gutter:12pt,align:horizon,[
```
subq   %rcx, %rax
irmovq $0, %rax
irmovq $1, %r10
cmovl  %r10, %rax
```
],[
每次为真多用 1 周期，每次为假节省 2 周期。阈值为 4 时，128 次比较中真假各半，预计净省 64 周期。只控制跳转的比较仍直接使用条件分支。
])
== 4.5　组合预测
`mixed.c` 的 32 轮中，每轮只有写数组时的 `x * 3` 可展开，`update(x, 7)` 内部的乘数是形参。按 64 位回绕从 5 开始迭代 `x = 7x + 3`，第 25～29 和第 31 轮的 `3x` 为负。预计三项分别节省 14784、93、46 周期，合计 *14923 周期*。相加成立的前提是三段变换互不改变对方的执行次数和停顿。

#chapter("正确性验证　/　05",c)[第 5 章　差分测试与缺陷修复]
== 5.1　构造参考状态
对不依赖特定求值顺序的合法输入，`tests/reference.py` 用 `gcc -std=c11 -fwrapv` 编译。标准 C 的有符号加减乘溢出属于未定义行为，编译器可假设它不会发生。`-fwrapv` 要求按补码回绕，使参考程序与 MiniC 的 32 位、64 位算术一致。若忽略它，表 4 第一行就缺少稳定的比较依据。

仅对被测文件用宏重命名入口，别名避开已有标识符。独立 C 外壳调用入口一次，输出完整的 `long` 返回值、全局标量和每个数组元素，避免进程退出码截断。对依赖求值顺序的程序，按 MiniC 规则手算并保存配套 JSON。

#tab([五个顺序敏感程序的预期状态（`tests/order/`）],(18%,43%,13%,26%),pad:4.5pt,
  [程序], [计算过程], [返回值], [最终全局状态],
  [binary], [左操作数为 1，右操作数为 2，求差], [−1], [g = 2],
  [arguments], [依次传入 1、2，函数返回前者减后者], [−1], [g = 2],
  [stack], [六个参数依次为 1 至 6，计算 1−2+3−4+5−6], [−3], [g = 6],
  [index], [先保存下标 0，再写入第一次调用的返回值], [1], [g = 1，buf = [1, 0]],
  [index_call], [第一次调用确定下标 1，第二次返回 2], [2], [g = 2，buf = [0, 2, 0]],
)
#small[`next()` 将初值为 0 的全局 `g` 加 1 后返回。`-fwrapv` 不约束 C 的实参求值顺序。]
== 5.2　还原状态并检查五种模式
`tests/simulator.py` 从本轮 `.yo` 中读取全局标签和小端初值。`yis` 只报告变化，因而先将寄存器置零，再以变化行右列覆盖寄存器和内存，按有符号 64 位解读。确认正常停机、`%rsp = 0x2000`、帧指针和保存寄存器复原后，比对完整状态与 `psim -t` 的 ISA 检查结果。指令超限和进程超时单独记录。

#tab([正式正确性检查汇总，每项对应一个程序与一种模式],(22%,14%,44%,20%),pad:4pt,
  [输入],[程序数],[判定依据],[通过 / 总项],
  [固定合法],[26],[GCC 参考状态及模拟器检查],[130 / 130],
  [固定非法],[29],[退出码、错误诊断及输出保护],[145 / 145],
  [求值顺序],[5],[表 9 手算状态及模拟器检查],[25 / 25],
  [随机程序],[100],[种子 2202～2301，判定同固定合法],[500 / 500],
  [*合计*],[*160*],[*无失败或超限*],[*800 / 800*],
)
#small[每项非法输入分别检查不生成新文件和不覆盖已有文件。除后端容量超限外，还核对文件名、行列和原因。另有 4 个基准 × 5 种模式的 20 条独立测量记录，均通过状态和 ISA 检查。]

#continued("正确性验证　/　05",c)[随机输入与独立回归测试]
== 5.3　约束随机输入并保留种子
`tests/generate.py` 选取长度为 1～8 的数组。循环从 0 开始，每次加一，迭代次数在 0 与数组长度之间，保证终止且下标合法。写入值、辅助函数返回式和入口返回式使用 `expr(2, …)`，条件使用 `expr(1, …)`。递归参数只限制生成函数内部的层数。种子 2202 产生了下式，外层还有一次无副作用的 `mix` 调用。

```c
buf[i] = mix(((- (-7L)) || (g == g)), i);
```
该例的循环上界为 0，编译时会解析这条语句，运行时不会执行。仅检查生成的代码无法判断运行时覆盖情况。两轮 GCC 验证中，26 个合法固定程序、4 个基准和 100 个随机程序的 130 份参考输出逐字节一致。
== 5.4　前端缺陷与后端独立测试
原前端接受越界常量下标，还把 `++i` 当作两个一元加号。修复后符号表保留数组长度，常量下标按表达式位宽求值再检查范围。词法阶段拒绝 `++` 和 `--`，保留合法的 `+ +i`。前端单元测试通过 AddressSanitizer 和 UndefinedBehaviorSanitizer 检查。

#tab([后端手工 AST 测试的实际覆盖范围（`tests/test_backend.c`）],(22%,36%,42%),pad:5pt,
  [测试], [选项与验证方式], [结果],
  [`test_width`], [默认选项执行两种加法，32 位例另与显式 `-O0` 的汇编比较], [通过，分别得到 −2147483648 和 2147483648，32 位例两份汇编相同],
  [`test_call`], [五种模式分别检查汇编并模拟], [通过，返回 42，`g = 6`，栈和保存寄存器复原],
  [`test_effects`], [五种模式分别检查汇编并模拟，另比较默认与显式基线], [通过，返回 1，`g = 6`，`buf = [3, 5]`，默认选项未继承上一次优化],
  [`test_limit`], [默认选项，仅检查生成结果和输出保护], [通过，1016 个元素恰好放下，1017 个元素触发错误且原文件不变],
)
== 5.5　验证优化保留副作用
#grid(columns:(54%,1fr),gutter:11pt,align:horizon,[
```c
buf[g] = next() * 3;
while (next() < 4)
    buf[1] = buf[1] + g;
while (0) next();
if (0 && next()) return 99;
if (1 || next())
    return next() * 0 + (next() == 6);
return 99;
```
],[
初始 `g` 与数组均为 0。第一次调用前确定写入位置，故首元素为 3。循环体只累加 2 和 3。零轮循环和短路跳过的调用不能修改 `g`。乘零仍调用一次使 `g` 变为 5，最后一次调用得到 6，比较为真并返回 1。
])
#small[模拟副本在调用 `main` 前给五个被调用者保存寄存器写入不同的非零值。六参数测试还检查调用点立即回收 16 字节，避免统一出口掩盖栈失衡。]

#chapter("性能实验　/　06",c)[第 6 章　性能测量与预测复核]
== 6.1　先记录预测，再独立测量
正式实验基于 `60a2e92`。预测快照与该提交的 `experiments/predictions.csv` 逐字节一致。`measure.py --check` 要求每个基准有三条单项预测，本轮另核对了四条 `-O1` 组合预测。测试通过后，测量脚本从 `psim -t` 末行读取周期 C、动态指令数 I 和 CPI，预测值单独写入预测列。

以同一输入的 `-O0` 周期 C₀ 为基准，节省周期 ΔC = C₀ − C，加速比 S = C₀ / C，CPI = C / I。预测误差等于实测节省减预测节省。加速比按整数周期计算，表中 CPI 保留模拟器输出的两位小数。

#tab([四个基准的工作量与组合优化效果（基线为 -O0，全开为 -O1）],(12%,29%,17%,17%,12%,13%),size:9pt,aligns:(left,left,right,right,right,right),
  [程序],[工作量],[基线周期],[全开周期],[节省周期],[加速比],
  [cmov],[累加 128 个比较结果],[6126],[5681],[445],[1.0783×],
  [loop],[写入 64 项前缀和],[2861],[2672],[189],[1.0707×],
  [mixed],[32 轮乘法与负数计数],[32846],[17923],[14923],[1.8326×],
  [mul],[64 次调用 `scale`],[32798],[3041],[29757],[10.7853×],
)
#small[GCC 参考返回值依次为 64、2016、6 和 934541579857070471。程序位于 `experiments/benchmarks/`，完整测量值见附录 B。]

#cap("图",[四个基准在相同输入下的总执行周期])
#let bar(n, color) = block(width:n / 35000 * 100%, height:7pt, fill:color)
#let pair(n,m) = grid(columns:(1fr,),row-gutter:2pt,bar(n,ink),bar(m,teal))
#block(width:100%,inset:(x:8pt,y:6pt))[
  #set text(size:9pt)
  #align(right)[#box(width:12pt,height:6pt,fill:ink) 基线 `-O0`　#box(width:12pt,height:6pt,fill:teal) 全开 `-O1`]
  #grid(columns:(50pt,1fr),row-gutter:9pt,align:horizon,
    [基准程序],[#align(right)[执行时间（周期）]],
    [cmov],pair(6126,5681),
    [loop],pair(2861,2672),
    [mixed],pair(32846,17923),
    [mul],pair(32798,3041),
    [],[#line(length:100%,stroke:.5pt+gray)
      #v(1pt)
      0 #h(1fr) 7000 #h(1fr) 14000 #h(1fr) 21000 #h(1fr) 28000 #h(1fr) 35000])
]
== 6.2　为何 CPI 上升仍然更快
`mul` 的动态指令数从 31640 降至 2393。优化删除了大量可连续执行的寄存器运算，剩余指令中访存与返回停顿占比上升，CPI 从 1.04 升至 1.27。但完成同一工作只需原来约 9.27% 的周期，因而总加速比达到 10.7853×。

#continued("性能实验　/　06",c)[逐项检验预测]
== 6.3　单项变换和组合结果
表 13 以相同程序的基线为参照。每个单元格按“预测 / 实测”排列，正数表示节省。16 项平均绝对误差和最大绝对误差均为 *0 周期*。

#tab([单项及组合优化节省周期（预测 / 实测，单位为周期）],(14%,23%,19%,19%,25%),aligns:(left,right,right,right,right),
  [程序],[常数乘法],[循环布局],[条件移动],[全开优化],
  [cmov],[0 / 0],[381 / 381],[64 / 64],[445 / 445],
  [loop],[0 / 0],[189 / 189],[0 / 0],[189 / 189],
  [mixed],[14784 / 14784],[93 / 93],[46 / 46],[14923 / 14923],
  [mul],[29568 / 29568],[189 / 189],[0 / 0],[29757 / 29757],
)
*常数乘法。* `mul` 少执行 29184 条指令和 192 次误判，净省 29568 周期。`mixed` 仅有 32 次乘法能展开，收益正好减半。`cmov` 和 `loop` 无匹配乘法。

*循环布局。* 128、64、32 轮循环实测分别节省 381、189、93 周期，与 3(N − 1) 一致。`loop` 的收益全部来自循环布局。

*条件移动。* `cmov` 多执行 64 条指令，却减少 64 次误判，净省 64 周期。`mixed` 的 26 次假和 6 次真净省 46 周期。`loop` 和 `mul` 的比较直接控制跳转，不产生布尔值。四个零收益组合的汇编均与各自基线逐字节一致。

== 6.4　从目标文件独立复算
对 20 份 `output.yo` 重放 `psim -v 2 -t`。按 `pipe-std.hcl`，分支未跳转记一次误判 B，清空两条错误路径指令。若 E 阶段加载的寄存器被 D 阶段读取，记一次加载相关 L，暂停 1 周期。每次返回 R 在 D、E、M 阶段使取指等待 3 周期。
#tab([逐周期跟踪中的事件次数，箭头表示基线到全开],(16%,28%,32%,24%),pad:4pt,aligns:(left,right,right,right),
  [程序],[误判 B（次）],[加载相关 L（次）],[返回 R（次）],
  [cmov],[192 → 1],[1283],[2],
  [loop],[64 → 1],[643],[2],
  [mixed],[282 → 129],[515],[33],
  [mul],[256 → 1],[451],[65],
)
#small[同一程序的 L、R 在五种模式下相同。按 `psim.c` 的计数口径，初始填充气泡不计入末行周期。20 行均满足 C = I + 2B + L + 3R。若停顿重叠，此式可能重复计数。]
#note[*复核 `mixed`。* 两种模式的 L、R 抵消，周期差为 (31668 − 17051) + 2 × (282 − 129) = 14923。剩下的 129 次误判来自 32 次形参乘法各 4 次，以及外层循环退出 1 次。]

#chapter("性能实验　/　07",c)[第 7 章　Y86-64 与 x86-64 对比]
`experiments/isa.sh` 对同一输入生成 GCC `-O2 -fwrapv` 的 x86-64 汇编及 MiniC 两种模式的 Y86-64 汇编。六份 Y86-64 文件均与正式基准使用的汇编逐字节一致。

#tab([整份汇编的静态指令数（条）],(12%,15%,14%,14%,45%),size:9.3pt,pad:4.5pt,aligns:(left,right,right,right,left),
  [程序],[GCC `-O2`],[`-O0`],[`-O1`],[Y86-64 变化来源],
  [mul],[10],[69],[55],[`Fscale` 从 32 条缩短到 18 条],
  [loop],[24],[61],[61],[调整跳转位置和条件，条数不变],
  [mixed],[22],[124],[109],[乘法少 14 条，生成布尔值少 1 条],
)
#small[仅计显式指令，排除标签、数据和伪指令。计入 GCC 保留的独立函数和 `endbr64`，也计入 Y86-64 设置栈顶、调用入口和停机的三条指令。静态条数不能换算成跨架构加速比。]
== 7.1　常数乘加与比例变址
GCC 将 `scale` 内联，`leaq` 借助基址、两倍索引和位移计算 3x + 1，无需访问内存。Y86-64 仍调用 `Fscale`，全开时用三条指令算 3x，再用五条指令完成加 1。乘法部分从 17 条静态指令减至 3 条，基线循环原本要重复执行，动态收益更大。
#grid(columns:(1fr,1fr),gutter:10pt,[
*GCC　内联后的循环*
```
leaq 1(%rax,%rax,2), %rax
subq $1, %rdx
jne  .L4
```
],[
*MiniC　仅计算 3x*
```
rrmovq %rax, %r10
addq   %rax, %rax
addq   %r10, %rax
```
])
在 `loop` 中，GCC 用 `movq %rdx, (%rcx,%rax,8)` 一次完成变址存储。Y86-64 仅有基址加位移，需先加载下标、翻倍三次、装入基址并相加，再保存地址、取值、取回地址和存储，共 10 条指令。循环布局使动态跳转减少 63 条，静态总数仍为 61 条。
== 7.2　变量乘法和符号判断
#tab([`mixed` 中三处操作的指令选择],(19%,40%,41%),size:9.3pt,pad:4pt,
  [操作],[x86-64　GCC `-O2`],[Y86-64　MiniC],
  [`update`],[独立函数用 `imulq`。内联后用 `leaq` 和 `subq` 算 8x − x，再加 3。],[两种模式都保留 33 条指令的 `Fupdate`，形参乘法仍循环 64 轮。],
  [写入数组],[`leaq (%rax,%rax,2), %rdx` 算 3x，写入已递增指针的前一项。],[显式计算目标地址。全开时把逐位乘法改为复制和两次加法。],
  [判断负数],[复用结果，用 `shrq $63, %rdx` 提取符号位并累加。],[重新寻址读取，用 `subq` 比较，基线用 `jl`，全开改用 `cmovl`。],
)

#chapter("讨论与结论　/　08",c)[第 8 章　敏感性、局限与结论]
== 8.1　何时条件移动会变慢
在 `cmov.c` 中，`i` 取 0～127，`i & 7` 的八个值各出现 16 次。设整数阈值 t 介于 0 和 8 之间，则真次数为 16t，假次数为 128 − 16t。在加载和返回停顿不变的条件下，单开 `--opt=cmov` 的预测节省为 2(128 − 16t) − 16t = 256 − 48t 周期。

#tab([条件移动的阈值敏感性，空缺实测值用破折号表示],(14%,14%,14%,28%,30%),aligns:(left,right,right,right,right),pad:4pt,
  [阈值 t], [真（次）], [假（次）], [预测节省（周期）], [正式实测节省（周期）],
  [0], [0], [128], [256], [—],
  [2], [32], [96], [160], [—],
  [4], [64], [64], [64], [64],
  [6], [96], [32], [−32], [—],
  [8], [128], [0], [−128], [—],
)
#cap("图",[单开条件移动相对基线的预测节省与实测点])
#block(width:100%,height:150pt)[
  #set text(size:9pt)
  #let xx(t) = 60pt + t * 44pt
  #let yy(n) = 93pt - n * .28pt
  #place(top+left,dx:0pt,dy:-1pt)[节省量（周期）]
  #for n in (-128,0,128,256) {
    place(top+left,dx:18pt,dy:yy(n)-5pt,box(width:32pt,align(right,str(n))))
    place(top+left,line(start:(xx(0),yy(n)),end:(xx(8),yy(n)),stroke:if n==0 {gray+.8pt}else{rule+.5pt}))
  }
  #place(top+left,line(start:(xx(0),yy(256)),end:(xx(8),yy(-128)),stroke:teal+1.6pt))
  #for t in range(0,9,step:2) {
    place(top+left,dx:xx(t)-5pt,dy:133pt,box(width:10pt,align(center,str(t))))
    place(top+left,dx:xx(t)-3pt,dy:yy(256-48*t)-3pt,circle(radius:3pt,fill:white,stroke:teal+1.4pt))
  }
  #place(top+left,dx:xx(4)-3.6pt,dy:yy(64)-3.6pt,circle(radius:3.6pt,fill:orange))
  #place(top+left,dx:250pt,dy:57pt,text(fill:orange,weight:"bold")[实测 (4, 64)])
  #place(top+left,dx:323pt,dy:25pt,text(fill:teal)[预测　256 − 48t])
  #place(top+left,dx:428pt,dy:133pt)[阈值 t]
]
表 17 与图 3 中，只有 t = 4 有实测数据。真比例超过三分之二时，基线经常用两条指令生成 1，条件移动则固定需要三条。模型预计从整数阈值 6 开始变慢。全开优化的 445 周期收益还包含循环布局节省的 381 周期。
== 8.2　适用范围与结论
100 个随机程序不能穷尽语法组合，动态下标越界不在保证范围内。内存和指令上限也限制了样本规模。标准 PIPE 的固定预测和停顿规则不能直接外推到带缓存、动态预测或乱序执行的处理器。表 15 的差异还包含内联与寄存器分配的影响。

本轮最大收益来自消除重复的逐位乘法。`loop` 则证明静态条数不变也能减少周期。16 条预测全部吻合，依赖固定输入、可推导的分支分布及稳定的加载和返回停顿。下一步可在 `mixed` 上检验跨函数常量传播，并用不同阈值实测条件移动的收益边界。

#chapter("附录　/　A",c)[附录 A　构建、验证与复现实验]
== A.1　环境与独立验证
正式环境为 Linux x86-64、Python 3.8.10、GCC 9.4.0、GNU Make 4.2.1。参考程序要求 32 位 `int` 和 64 位 `long`。按 `README.md` 构建课程 Archlab 的命令行工具，脚本优先查找 `PATH`，再查找 `archlab-handout/sim`。以下命令从仓库根目录运行。

```
make -B
./minicc -O1 tests/valid/bounds.c -o /tmp/minic-bounds.ys
make test-frontend
gcc -I中间层 -Isrc/frontend -std=c11 -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    tests/test_frontend.c src/frontend/*.c -o /tmp/minic-test-frontend
/tmp/minic-test-frontend
gcc -I中间层 -std=c11 -O2 -Wall -Wextra -Wpedantic \
    tests/test_backend.c src/backend/*.c -o /tmp/minic-test-backend
/tmp/minic-test-backend --simulate
python3 tests/run.py --self-test
```
前端测试的六条非法输入诊断和后端 `limit.c` 的超限诊断均为预期输出。`--simulate` 要求后端用例实际通过 `yas` 和 `yis`。工具自测 15 项通过，包含日志解析、模式隔离及 CSV 计算。规格第 2.6 节的示例还原出未变化的零值，第 2.9 节示例返回 17，栈指针恢复到 `0x2000`，ISA 检查通过。
== A.2　完整运行
```
bash experiments/run.sh
bash experiments/isa.sh
```
`run.sh` 先校验预测表，再执行 `make` 和 `python3 tests/run.py`。正确性测试通过后才测量基准。`tests/support.py` 将每个模拟器的指令上限设为 1000000，每个子进程超时设为 10 秒。`isa.sh` 另生成 `mul`、`loop`、`mixed` 的九份汇编。
== A.3　数据与文件
默认在 `artifacts/` 下创建独立目录。正式运行记录如下，重跑时须使用当轮打印的目录名。原始日志只保存在本机。

- `tests-zkposw0p/` 的 `results.jsonl` 保存逐项结果，`random/` 保存随机源码。
- `bench-fwr0281i/` 保存预测快照、结果表、预期状态、汇编、目标文件和模拟器日志。测量脚本更新 `experiments/results.csv` 前将已有结果备份为 `previous.csv`。
- `isa-POBAA9EY/` 保存源程序、GCC 版本和对比汇编。逐周期统计需另执行附录 C。

#chapter("附录　/　B",c)[附录 B　五种模式的完整数据]
表 18 使用 `experiments/results.csv` 的 20 行结果，并补入跟踪复算的差值。所有记录的状态均为 `pass`，四个固定输入均无随机种子。模式名与命令行完全一致。
#tab([标准 PIPE 的测量、预测与指令差值],(10%,17%,9%,9%,7%,9%,8%,9%,9%,13%),size:8.7pt,pad:5.6pt,aligns:(left,left,right,right,right,right,right,right,right,right),
  [程序],[模式],[C],[I],[CPI],[ΔI],[ΔB],[预测],[实测],[加速比],
  [cmov], [`-O0`], [6126], [4453], [1.38], [—], [—], [—], [0], [1.000000],
  [cmov], [`--opt=mul`], [6126], [4453], [1.38], [0], [0], [0], [0], [1.000000],
  [cmov], [`--opt=loop`], [5745], [4326], [1.33], [127], [127], [381], [381], [1.066319],
  [cmov], [`--opt=cmov`], [6062], [4517], [1.34], [-64], [64], [64], [64], [1.010558],
  [cmov], [`-O1`], [5681], [4390], [1.29], [63], [191], [445], [445], [1.078331],
  [loop], [`-O0`], [2861], [2084], [1.37], [—], [—], [—], [0], [1.000000],
  [loop], [`--opt=mul`], [2861], [2084], [1.37], [0], [0], [0], [0], [1.000000],
  [loop], [`--opt=loop`], [2672], [2021], [1.32], [63], [63], [189], [189], [1.070734],
  [loop], [`--opt=cmov`], [2861], [2084], [1.37], [0], [0], [0], [0], [1.000000],
  [loop], [`-O1`], [2672], [2021], [1.32], [63], [63], [189], [189], [1.070734],
  [mixed], [`-O0`], [32846], [31668], [1.04], [—], [—], [—], [0], [1.000000],
  [mixed], [`--opt=mul`], [18062], [17076], [1.06], [14592], [96], [14784], [14784], [1.818514],
  [mixed], [`--opt=loop`], [32753], [31637], [1.04], [31], [31], [93], [93], [1.002839],
  [mixed], [`--opt=cmov`], [32800], [31674], [1.04], [-6], [26], [46], [46], [1.001402],
  [mixed], [`-O1`], [17923], [17051], [1.05], [14617], [153], [14923], [14923], [1.832617],
  [mul], [`-O0`], [32798], [31640], [1.04], [—], [—], [—], [0], [1.000000],
  [mul], [`--opt=mul`], [3230], [2456], [1.32], [29184], [192], [29568], [29568], [10.154180],
  [mul], [`--opt=loop`], [32609], [31577], [1.03], [63], [63], [189], [189], [1.005796],
  [mul], [`--opt=cmov`], [32798], [31640], [1.04], [0], [0], [0], [0], [1.000000],
  [mul], [`-O1`], [3041], [2393], [1.27], [29247], [255], [29757], [29757], [10.785268],
)
#small[C 为总周期，I 为动态指令数（条），CPI 单位为周期/条。ΔI（条）、ΔB（次）分别为基线减当前模式的指令数与误判次数。预测和实测均为相对基线的节省周期。加速比无量纲。破折号表示基线本身无预测或无需做差。]
== B.1　交叉核验
以 `cmov` 单开条件移动为例，ΔI = −64、ΔB = 64。按跟踪计算，节省 −64 + 2 × 64 = 64 周期。直接读取周期列也得到 6126 − 6062 = 64，预测误差为零。

`mixed` 全开的加速比为 32846 / 17923 ≈ 1.832617。表 12 为便于比较保留四位小数，本表保留原 CSV 的六位小数。若某项优化增加了周期，应保留负节省值。

#chapter("附录　/　C",c)[附录 C　逐周期事件复算]
`run.sh` 和 `isa.sh` 不自动生成表 14。将 `bench` 指向附录 A 所述的基准目录，使用同一版标准 PIPE。下列命令按 `pipe-std.hcl` 的译码规则筛选 D 阶段真正读取的寄存器，与同一周期 E 阶段加载的目的寄存器比较。每次返回只在 E 阶段计一次。
```
bench=artifacts/bench-fwr0281i
PYTHONPATH=tests python3 -B - "$bench" <<'PY'
from pathlib import Path
import csv, re, subprocess, sys
from support import LIMIT, tool

bench = Path(sys.argv[1])
with (bench / "results.csv").open() as f:
    rows = list(csv.DictReader(f))
out = csv.writer(sys.stdout)
out.writerow("program mode cycles instructions not_taken load_use ret residual".split())
pattern = re.compile(
    r"D: instr = (\w+), rA = (\S+), rB = (\S+), .*\n"
    r"E: instr = (?:mrmovq|popq), .*\n .*dstM = (\S+),")
for row in rows:
    name, mode = Path(row["program"]).stem, row["mode"].lstrip("-")
    obj = bench / name / mode / "output.yo"
    t = subprocess.check_output([tool("psim"), "-v", "2", "-t", "-l",
                                 str(LIMIT), str(obj)], text=True)
    assert row["status"] == "pass" and "ISA Check Succeeds" in t
    c, i = int(row["cycles"]), int(row["instructions"])
    assert t.rstrip().endswith(f"CPI: {c} cycles/{i} instructions = {row['cpi']}")
    b, r, loads = t.count("branch not taken"), t.count("E: instr = ret,"), 0
    for op, a, base, dst in pattern.findall(t):
        src = set()
        if op in "rrmovq rmmovq addq subq andq xorq pushq".split() or op.startswith("cmov"):
            src.add(a)
        if op in "rmmovq mrmovq addq subq andq xorq".split():
            src.add(base)
        if op in ("pushq", "popq", "call", "ret"):
            src.add("%rsp")
        loads += dst != "----" and dst in src
    out.writerow([name, mode, c, i, b, loads, r, c - i - 2*b - loads - 3*r])
PY
```
#small[输出 20 行数据。`not_taken`、`load_use`、`ret` 分别为 B、L、R 的次数。`residual` 为 C − I − 2B − L − 3R，单位为周期。正式运行的所有残差均为 0。若模拟器跟踪格式不同，应先核对字段和源寄存器判定。]
