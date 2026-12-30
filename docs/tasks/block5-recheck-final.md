# 块 5 任务书：独立重建复核 + 封面/第 4 章/参考文献 + 终审编译

- **负责人**：汤英琦
- **Git 分支**：`block5-recheck-final`
- **独占修改范围**：
  - `evidence/recheck/`
  - `report/config.tex`
  - `report/sections/00-cover.tex`、`06-summary.tex`、`07-references.tex`
  - （终审合并阶段）检查 `report/main.tex` 并编译验证 `report/main.pdf`

---

## 阶段 1（无需等待他人，发包即可立即开工）

1. **独立环境重建复核（指导书第 6 节硬性要求）**：
   - 在自己电脑的**全新空白目录**中，从 `archives/03-qemu-labs.zip` 重新解压；
   - 运行 `python3 tools/check.py` 与 `bash tools/debug.sh`，验证 12 行 `PASS` 与 4 个断点全部通过；
   - 将本机版本信息、`results.txt`、重建命令和核验结论保存到 `evidence/recheck/recheck-log.txt`。
2. **完善封面配置（`report/config.tex`）**：
   - 核对并补全专业班级、授课教师、日期、6 位成员姓名（如已有学号则同步核对封面与分工表）。
3. **撰写第 4 章总结与分工（`report/sections/06-summary.tex`）**：
   - 先读原模板 `06-summary.tex` 的小节与表格结构；
   - 撰写本组收获、仍存在的限制（如未启用多核 SMP、未实现完整用户态地址隔离与超时链表等）与改进方向；
   - 填全 **6 位成员的分工与交叉复核表**（简沅晞、刘展硕、李旺盛、杨双瑞、汤英琦、郑乐岩，包含各自承担任务、可核查产出和复核人）。
4. **撰写规范参考文献（`report/sections/07-references.tex`）**：
   - 至少列出 **5～6 篇**实际查阅的权威资料，严格保持键名与全组一致：
     - `course`：重庆大学 2026 操作系统课程大作业源码包（UniProton / miniEuler `03-qemu-labs`）
     - `arch`：Arm Limited, *Arm Architecture Reference Manual for A-profile architecture*
     - `platform`：QEMU Project, *QEMU System Emulation User's Guide — ARM `virt` board*（及 OrangePi KunPeng Pro 手册）
     - `tools`：GNU Project, *GCC / GNU ld / GDB Documentation*
     - `book`：操作系统经典教材（如 Remzi H. Arpaci-Dusseau《操作系统导论 OSTEP》或 Silberschatz《操作系统概念》）

## 阶段 2（块 1～4 的 PR 合入 `main` 后，约 20 分钟收尾）

1. **从候选提交包空目录复核 `s11-opt`（关键验收）**：
   - 将仓库中的 `labs/s11-opt/`（或候选最终提交包）复制到全新空白目录，使用其自带的 `tools/check.py 5 5c 10 10c` 独立重建并复测 1000/500 Hz 与 Shell（含 `help`/`tstat`）；
   - 运行 `evidence/s11-opt/` 中的统计脚本，核对能否从原始日志重算出 `S11` 图表数据，结果追加写入 `evidence/recheck/recheck-log.txt`。
2. **终审编译 PDF**：
   - 拉取最新 `main`，把 `report/config.tex` 中的 `\showguidancetrue` 改为 `\showguidancefalse`；
   - 在 `report/` 目录连续运行三次 `xelatex main.tex`（或上传 Overleaf 用 XeLaTeX 编译）；
   - 逐页检查生成的 PDF：无 `??` 警告、无 `\fillin`/`〔〕`/`待补` 残留、`cqu-name.png`/`cqu-emblem.png` 及 `S00.png`～`S11.png` 全部清晰显示。
3. 提交终审 PR。
