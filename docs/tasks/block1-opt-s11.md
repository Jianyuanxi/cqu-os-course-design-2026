# 块 1 任务书：基线真源 + 自主优化（S11）+ 真机镜像 + PR 合并

- **负责人**：简沅晞（组长）
- **Git 分支**：`block1-opt-s11`
- **独占修改范围**：
  - `labs/s11-opt/`、`labs/04-kp-realboard/`
  - `evidence/env.txt`、`evidence/run-base/`、`evidence/lab1-group/`、`evidence/02-prefix/`、`evidence/s11-opt/`
  - `report/sections/05b-opt.tex`、`report/images/S11.png`

---

## 阶段 0：生成全组唯一数据真源（推到 `main` 后发给全组）

1. **环境与压缩包校验（`evidence/env.txt`）**：
   - 记录 `uname -a`、Ubuntu/Linux 版本、`cmake` / `python3` / `aarch64-linux-gnu-gcc` / `qemu-system-aarch64` / `gdb-multiarch` / `dtc` 版本；
   - 运行 `sha256sum archives/01-kp-source.zip archives/02-qemu-port.zip archives/03-qemu-labs.zip` 写入 `env.txt`；
   - 导出当前 QEMU `virt` 设备树 `virt.dts` 节选存入 `evidence/run-base/virt.txt`。
2. **全套实验与 4 个 GDB 断点（`evidence/run-base/`）**：
   - 在 `labs/03-qemu-labs/` 运行 `python3 tools/check.py` 确认 12 行 `PASS`；
   - 运行 `bash tools/debug.sh` 生成 `lab1/4/8/10` 的 `gdb.txt`；
   - 将关键文本证据（`results.txt`、各 lab 的 `build.txt`/`elf.txt`/`SHA256SUMS`/`serial.uart`/`qemu.txt`/`input.txt`/`gdb.txt`）归档到 `evidence/run-base/`（不需要复制大体积 `.elf`/`.bin`）。
3. **lab1 改组号对照（`evidence/lab1-group/`）**：
   - 在独立临时副本修改 `lab1/src/main.c` 中 `OS-L1` → `OS-G02`，按指导书 2.2 手工构建并运行；
   - 保存修改前后的 `SHA256SUMS`、`strings` 输出、`od -An -tx1` 串口字节与 `serial.uart`。
4. **02 vs 03 前缀误匹配复现（`evidence/02-prefix/`）**：
   - 构建 `labs/02-qemu-port/lab10`，通过脚本向其输入 `topxxx\r` 并捕获原始串口，保存为 `02-topxxx.uart`，与 `03` 版输出并排归档。

## 阶段 1：自主优化（`labs/s11-opt/` + `evidence/s11-opt/` + `05b-opt.tex` + `S11.png`）

**三 Agent 模式**按[开工必读](../s11/开工必读.md)拆分下方第 1～3 项。C 独占初始化和正式验收，A 负责定时器，B 负责 Shell。第 4 项、阶段 0 和阶段 2 均不在此次分工内。

1. **搭建独立可复现的 `labs/s11-opt/`（防误跑原版）**：
   - 复制 `labs/03-qemu-labs/` 下的 `tools/`（含 `check.py`、`qemu.sh`、`virt.cmake`、`memory.c`）、`lab5/`、`lab10/` 到 `labs/s11-opt/`，**严禁调用原版 `03-qemu-labs/tools/check.py`**（原版会 `os.chdir` 切回原版目录）；
   - 所有验证日志中必须记录实际构建的源码路径与 ELF SHA-256 哈希。
2. **核心优化 1：`CNTP_CVAL_EL0` 绝对比较值递增 + 过期槽位保护与双计数**：
   - 修改 `labs/s11-opt/lab5` 与 `lab10` 的 `bsp/timer.c`、`kernel/tick/prt_tick.c`：使用 `CNTP_CVAL_EL0` 维护绝对目标时刻 `g_nextCompareVal += cycle`；过期时推进到下一个对齐槽位，分别记录 `g_missedTicks`（跳过周期数）与 `g_skipEvents`（发生跳过的中断次数）；
   - 固定同一 QEMU 参数、打印量与采样窗口，在 **正常负载** 与 **人为延迟** 条件下，对原版 `TVAL` 与保护版 `CVAL` 在 `1000 Hz` / `500 Hz` 下各跑 **10 轮**（每轮用末次累计值计算频率，保留失败轮次）；
   - 将原始采样日志、汇总统计与**可复算的统计脚本**全部存入 `evidence/s11-opt/`。
3. **核心优化 2：Shell 扩展 `help` 与 `tstat` 命令**：
   - 在 `labs/s11-opt/lab10/src/kernel/shell/shmsg.c` 新增 `help` 和 `tstat`（打印 `CVAL` 模式、实时折算频率、误差、`g_missedTicks`、`g_skipEvents`、`dropped`）；
   - 使用 `labs/s11-opt/tools/check.py 5 5c 10 10c` 回归验证全部 PASS，并单独测试 `help`、`tstat` 及非法输入，日志存入 `evidence/s11-opt/shell-tstat.uart`。
4. **撰写报告 3.2 节与生成 `S11.png`**：
   - 绘制高清对照图 `report/images/S11.png`（展示改前 vs 改后 10 轮频率误差、离散程度、延迟场景对比与 `tstat` 输出）；
   - 填完 `report/sections/05b-opt.tex` 所有表格与分析（明确讨论跳过过期槽位后逻辑 Tick 仍可能落后的权衡），不留 `\fillin` 与 `\blankrow`。

## 阶段 2（可选 Bonus）：真机镜像准备与 PR 审核

- 将 `CNTP_CVAL_EL0` + `tstat` 合入 `labs/04-kp-realboard/lab10/src/`，交叉编译并用 `pack_310b_image.py` 产出并验证 `miniEuler_310b.img`（不提交大镜像到 Git，保留构建校验日志）；若约到开发板，按 `docs/references/真机上板指南.pdf` 上板录屏。
- 审核并合并块 2～6 的 PR，确认无越界文件修改和假数据。
