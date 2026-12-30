# AGENTS.md — 重庆大学 2026 操作系统课程大作业协作规范与仓库导图

> 本文件是本仓库唯一的 AI 协作入口规范（`CLAUDE.md` 与 `GEMINI.md` 均直接引用本文件）。任何智能体（Codex / Claude Code / Gemini / Cursor）接手任务前，**必须先通读本文件**，再按导图读取自己负责块的任务书。

## 1. 仓库导图（先看地图再动手）

```text
.
├── AGENTS.md / CLAUDE.md / GEMINI.md   # 全局规范与导图（只读，仅组长修改）
├── archives/                           # 三个官方原始压缩包（保留用于 sha256sum 与独立重建，严禁修改）
│   ├── 01-kp-source.zip
│   ├── 02-qemu-port.zip
│   └── 03-qemu-labs.zip
├── docs/
│   ├── references/                     # 官方 PDF（实验指导书、报告模板预览、真机上板指南、鲲鹏Pro手册）
│   ├── plan.md                         # 本组满分技术方案（基础要求 + S11优化 + 真机上板）
│   ├── workflow.md                     # 多人 AI 并行协作流程、分支与 PR 规则
│   └── tasks/                          # 6 块独立任务书（每人只读并执行自己那一块）
│       ├── block1-opt-s11.md           # 块1（简沅晞）：基线 + S11优化 + 真机镜像 + PR审核
│       ├── block2-part1.md             # 块2（刘展硕）：第1章 + lab1/2/4/5 + S00/S01/S02/S04/S05
│       ├── block3-part2.md             # 块3（李旺盛）：lab6/7/8 + S06/S07/S08
│       ├── block4-shell-fault.md       # 块4（杨双瑞）：lab10/10c + 3.1故障定位 + S10
│       ├── block5-recheck-final.md     # 块5（汤英琦）：独立重建复核 + 封面/第4章/参考文献 + 终审编译
│       └── block6-video.md             # 块6（郑乐岩）：5分钟讲解视频 + 最终提交包组装
├── labs/
│   ├── 01-kp-source/                   # 官方原版鲲鹏源码（只读，用于查原始配置与差异对比）
│   ├── 02-qemu-port/                   # 官方 QEMU 移植对照版（只读，用于复现 topxxx 前缀误匹配）
│   ├── 03-qemu-labs/                   # 主线完整实验版（主实验与 4 对照，含实验指导书.md 与 check.py）
│   ├── 04-kp-realboard/                # 真机上板 Bonus 工程（OrangePi KunPeng Pro / Ascend 310B）
│   └── s11-opt/                        # 块1独占：本组自主改进版源码（CNTP_CVAL_EL0 + tstat）
├── evidence/                           # 【全组唯一数据真源】由块1生成基础与S11证据；块5独占写入 recheck/；其余块只读
│   ├── env.txt                         # 统一 Linux/工具链版本 + 三个源码 zip 的 sha256sum
│   ├── run-base/                       # 03-qemu-labs 12项PASS + 4个GDB断点完整 out/
│   ├── lab1-group/                     # lab1 替换组号标记前后 ELF/BIN 哈希与串口字节
│   ├── 02-prefix/                      # 02-qemu-port 输入 topxxx 前缀误匹配原始串口日志
│   ├── s11-opt/                        # S11 改动前后多轮定量数据与统计结果
│   └── recheck/                        # 块5独占：独立目录解压复跑 check.py 的核验记录
├── report/                             # XeLaTeX 报告工程（已物理拆分为零冲突子文件）
│   ├── main.tex / config.tex / reportstyle.sty
│   ├── images/                         # 严禁删改 cqu-name.png、cqu-emblem.png；截图小写 S00.png~S11.png
│   └── sections/                       # 每块独占对应 .tex，见下表
└── video/                              # 块6独占：5分钟讲解视频脚本、录屏与成片
```

## 2. 智能体标准启动流程

**S11 三 Agent 功能开发入口**：收到 S11-A、S11-B、S11-C 或从对应分工目录启动时，先读 [开工必读](docs/s11/开工必读.md) 和本角色入口。三者都属于块 1，按下方第 2 步读完背景后，仅执行角色清单。此模式由协调者统一管理工作区和 Git，取代下方个人切分支、提 PR 步骤。未指定角色时不得自行认领整个块 1。

1. 确认你正在为哪一块工作（看用户提示或当前分支名 `blockN-*`）。
2. 按顺序阅读：本文件 `AGENTS.md` → `docs/plan.md` → `docs/workflow.md` → `docs/tasks/blockN-*.md`。
3. 如涉及实验原理与验收标准，直接读 `labs/03-qemu-labs/实验指导书.md`（纯 Markdown，无需解析 PDF）。
4. 如需引用真实运行数据，**只从 `evidence/` 读取**；若发现 `evidence/` 尚未生成（阶段 0 未完成），先提醒组长完成阶段 0，切勿自行编造数据。
5. 只在自己分支 `blockN-*` 和独占文件范围内修改，完成后自检并提 PR 等待组长合并。

## 3. 五条铁律（违反直接打回 PR）

1. **物理文件隔离（严禁跨界修改）**：
   - **块 1（简沅晞）**：`labs/s11-opt/`、`labs/04-kp-realboard/`、`evidence/run-base/`、`evidence/lab1-group/`、`evidence/02-prefix/`、`evidence/s11-opt/`、`evidence/env.txt`、`report/sections/05b-opt.tex`、`report/images/S11.png`。
   - **块 2（刘展硕）**：`report/sections/02-design.tex`、`report/sections/03-architecture.tex`、`report/sections/04a-lab1-5.tex`、`report/images/S00.png`、`S01.png`、`S02.png`、`S04.png`、`S05.png`。
   - **块 3（李旺盛）**：`report/sections/04b-lab6-8.tex`、`report/images/S06.png`、`S07.png`、`S08.png`。
   - **块 4（杨双瑞）**：`report/sections/04c-lab10.tex`、`report/sections/05a-fault.tex`、`report/images/S10.png`。
   - **块 5（汤英琦）**：`report/config.tex`、`report/sections/00-cover.tex`、`report/sections/06-summary.tex`、`report/sections/07-references.tex`、`evidence/recheck/`（终审时可配合组长微调 `report/main.tex`）。
   - **块 6（郑乐岩）**：`video/`。
   - **严禁任何人修改**：`archives/`、`labs/01-kp-source/`、`labs/02-qemu-port/`、`report/sections/01-assignment.tex`、`report/images/cqu-name.png`、`report/images/cqu-emblem.png`。
2. **数据真实性铁律**：
   - 所有 ELF 地址、寄存器值、Tick 采样、SHA-256 哈希、串口原始输出必须来自 `evidence/` 中本组真实运行产物。
   - **严禁把 `labs/03-qemu-labs/samples/` 里的官方参考日志当作本组结果写进报告或截图**。
3. **LaTeX 规范与统一引用键**：
   - 全部正文使用简体中文，代码/命令/寄存器/符号名保持原样。
   - 参考文献统一使用 `report/sections/07-references.tex` 预置键名：`\cite{course}`（课程源码包）、`\cite{arch}`（ARMv8-A 架构手册）、`\cite{platform}`（QEMU virt / 鲲鹏 Pro 平台资料）、`\cite{tools}`（GCC/LD/GDB 工具链手册）、`\cite{book}`（操作系统教材/参考书），如需新增键名由块 5 统一登记。
   - 替换掉自己负责章节内所有 `\fillin{...}` 与 `\blankrow{...}` 占位符，保留 `\guide{...}` 与否不影响（终审时由块 5 在 `config.tex` 改为 `\showguidancefalse` 统一隐藏）。
4. **截图规范**：
   - 文件名严格采用 **大写 `S` + 两位数字 + 小写 `.png`**：`S00.png`、`S01.png`、`S02.png`、`S04.png`、`S05.png`、`S06.png`、`S07.png`、`S08.png`、`S10.png`、`S11.png`。
   - 清晰可读（建议高分屏/无损 PNG），每张图须能一眼看到关键数据、命令或实验编号，多张小图可横向/网格拼接为一张图并加清晰标注。
5. **Git 与 PR 铁律**：
   - 绝不直接向 `main` 推送，绝不 `git push --force`。
   - 所有工作在分支 `blockN-<简短英文描述>` 上完成，提交前检查 `git status` 确保未混入编译缓存（`labs/*/out/`、`*.aux`、`*.log`）或他人独占文件。
