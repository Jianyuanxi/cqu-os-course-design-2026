# 6 人 AI 并行协作流程与接口规范（workflow.md）

六人分工按交付物划分。块 1 的 S11 功能开发另按[三 Agent 分工](s11/开工必读.md)执行，先初始化，再并行开发，最后串行采样。下文 Git 流程仅由块负责人在获得授权后执行。

## 1. 三阶段流水线（先推基础真源，再全员并行）

### 阶段 0：基础真源构建（组长块 1 先行，约 40 分钟）
- 组长在统一 Linux/WSL2 环境中跑出全部基础实验证据并提交到 `main`：
  - `evidence/env.txt`（工具链版本 + `archives/0*.zip` 的 `sha256sum`）
  - `evidence/run-base/`（`labs/03-qemu-labs` 跑完 `check.py` 12 项 PASS + `debug.sh` 4 个 GDB 断点）
  - `evidence/lab1-group/`（`lab1` 副本修改 `OS-L1` → `OS-G02` 前后哈希与串口记录）
  - `evidence/02-prefix/`（`labs/02-qemu-port` 与 `03` 输入 `topxxx` 前缀误匹配对比记录）
- 阶段 0 推上 `main` 后，全组立即拥有**唯一基础数据真源**，无需等待 S11 完成即可同步开工。

### 阶段 1：全员完全并行（块 1～6 同时开工，零文件冲突）
- **块 1**：在 `block1-opt-s11` 分支开发 `labs/s11-opt/`（配齐独立 `tools/`）、跑 10 轮对照数据、写 `05b-opt.tex` 与 `S11.png`；
- **块 2、块 3、块 4**：基于 `evidence/` 同步完成各自独占的报告章节与 `S00`～`S10` 截图；
- **块 5**：独立新目录复跑 `archives/03-qemu-labs.zip`，填写 `config.tex`、第 4 章分工表与参考文献；
- **块 6**：撰写 5 分钟讲稿并录制前 4 分钟基础演示画面。

### 阶段 2：合拢复核与终审（约 20 分钟）
- 块 1～4 的 PR 合入 `main` 后，块 5 从最终候选提交包的空目录复核 `s11-opt`（回归 5/5c/10/10c、Shell 扩展命令及用原始日志重算 `S11` 图表），将 `report/config.tex` 设为 `\showguidancefalse` 并运行三次 `xelatex main.tex` 导出终稿 PDF；
- 块 6 补录最后 1 分钟 `S11` 改进画面导出成品视频，按命名要求打包提交。

---

## 2. 小组 6 块分工总表

| 块号 | 负责人 | Git 分支名 | 独占修改范围 | 核心交付物 |
|---|---|---|---|---|
| **块 1** | 简沅晞（20241212，组长） | `block1-opt-s11` | `labs/s11-opt/`、`labs/04-kp-realboard/`、`evidence/{env.txt,run-base,lab1-group,02-prefix,s11-opt}`、`report/sections/05b-opt.tex`、`report/images/S11.png` | 唯一真源 `evidence/`、自主优化代码与 10 轮对照实验、3.2 节、`S11.png`、PR 审核合并、真机镜像 |
| **块 2** | 刘展硕（20241277） | `block2-part1` | `report/sections/02-design.tex`、`03-architecture.tex`、`04a-lab1-5.tex`、`report/images/S00,S01,S02,S04,S05.png` | 第 1 章（设计+架构）+ 第 2.1～2.4 节（`lab1/2/4/5`）+ 5 张证据图 |
| **块 3** | 李旺盛（20241158） | `block3-part2` | `report/sections/04b-lab6-8.tex`、`report/images/S06,S07,S08.png` | 第 2.5～2.7 节（`lab6/7/8`）+ 3 张证据图 |
| **块 4** | 杨双瑞（20244926） | `block4-shell-fault` | `report/sections/04c-lab10.tex`、`05a-fault.tex`、`report/images/S10.png` | 第 2.8 节（`lab10/10c`）+ 第 3.1 节（故障现象与定位）+ `S10.png` |
| **块 5** | 汤英琦（20241280） | `block5-recheck-final` | `report/config.tex`、`report/sections/00-cover.tex`、`06-summary.tex`、`07-references.tex`、`evidence/recheck/` | 独立新目录重建复核记录、封面/第 4 章/参考文献、合拢后 XeLaTeX 终审 PDF |
| **块 6** | 郑乐岩（20241257） | `block6-video` | `video/` | 5 分钟讲解视频脚本、录屏剪辑配音成片、最终提交压缩包清单 |

*(注：若某位成员当天时间不足，可直接由相邻块吸收，文件边界无需任何改动。)*

---

## 3. 分支与 PR 操作标准

每位成员的 Agent 必须遵守以下 Git 流程：

```bash
# 1. 拉取最新 main 并切出本块分支
git checkout main
git pull origin main
git checkout -b blockN-<topic>

# 2. 只修改本块独占文件，完成后自检
git status
git diff --stat

# 3. 提交并推送分支（严禁 push main 或 --force）
git add <本块独占文件>
git commit -m "blockN: <简明中文说明>"
git push -u origin blockN-<topic>

# 4. 创建 PR（若已装 gh CLI）
gh pr create --base main --head blockN-<topic> --title "blockN: <标题>" --body "<自检清单与产出说明>"
```

---

## 4. 数据与图表接口契约

1. **`evidence/` 目录契约**：
   - `evidence/env.txt`：含 `uname -a`、各工具版本号、`archives/0*.zip` 的 `sha256sum`。
   - `evidence/run-base/results.txt`：12 行 `PASS` 汇总。
   - `evidence/run-base/lab*/`：每个实验的 `build.txt`、`elf.txt`、`asm.txt`、`SHA256SUMS`、`serial.uart`、`qemu.txt`，以及 `lab1/4/8/10` 的 `gdb.txt`。
   - `evidence/lab1-group/`：修改 `OS-L1` 为 `OS-G02` 前后的 `SHA256SUMS`、`strings.txt`、`serial.uart`、`od.txt`。
   - `evidence/02-prefix/`：`02-qemu-port` 与 `03-qemu-labs` 输入 `topxxx` 的原始串口对比。
   - `evidence/s11-opt/`：`TVAL` vs `CVAL` 10 轮原始采样 CSV/JSON、汇总统计表、`tstat` 交互日志。
2. **截图与拼图规范**：
   - 所有截图统一存放在 `report/images/Sxx.png`（严格小写扩展名）。
   - 终端文本类证据可通过清晰的高 DPI 终端截图或 Python/Matplotlib 将真实原始日志渲染为高分辨率无损 PNG（深色终端风格或白底高清图表，字号清晰、不裁切关键字段），并标注实验编号、源码版本和输入命令。
3. **LaTeX 参考文献键名契约**：
   - `\cite{course}`：课程源码包（UniProton / miniEuler 03-qemu-labs）
   - `\cite{arch}`：Arm Architecture Reference Manual for A-profile architecture
   - `\cite{platform}`：QEMU ARM `virt` Platform Documentation / OrangePi KunPeng Pro 手册
   - `\cite{tools}`：GCC / GNU Binutils (ld) / GDB 官方手册
   - `\cite{book}`：操作系统教材（如 OSTEP / Silberschatz《操作系统概念》）
