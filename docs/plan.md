# 本组满分技术方案（plan.md）

## 1. 总体目标与技术栈

本项目基于华为 **UniProton 课程教学版（miniEuler）**，以 **满分交付** 为标准，完成从 AArch64 裸机启动到串口交互 Shell 的完整构建、对照分析、自主内核优化与可选真机上板。

- **编程语言**：C（C99/GNU99）+ AArch64 汇编（ARMv8-A）
- **构建与仿真工具链**：`CMake` + `aarch64-linux-gnu-gcc` + `QEMU virt (Cortex-A53, GICv3, PL011, 256M RAM)` + `gdb-multiarch` + `dtc`
- **真机上板平台（Bonus）**：OrangePi KunPeng Pro（Ascend 310B / Hi1910B，4 核 TaishanV200M，48 MHz 物理晶振，Micro USB `UART0`）
- **报告排版**：XeLaTeX（官方 `Overleaf报告模板`，已按章节拆分为零冲突子文件）

---

## 2. 必须完成的基础与对照功能（100% 对标指导书）

1. **全套自动化验收（12/12 PASS）**：在 `labs/03-qemu-labs` 下运行 `python3 tools/check.py`，全部通过：
   - 8 个主实验：`lab1`、`lab2`、`lab4`、`lab5`、`lab6`、`lab7`、`lab8`、`lab10`
   - 4 个对照实验：`lab5c`（500 Hz）、`lab6c`（交换优先级 35/30）、`lab7c`（信号量初值 1）、`lab10c`（满队列 300 字节丢 29 字节后恢复）
2. **4 个 GDB 断点现场取证**：运行 `bash tools/debug.sh`，完整保存并交叉核对：
   - `lab1` 断在 `main`（PC、SP、栈顶符号、`out_str`）
   - `lab4` 断在 `OsExcHandleFromLowElEntry`（`ESR=0x56000000`、`xregs[22]=1`、`xregs[30]` 字符串）
   - `lab8` 断在 `main`（`SCTLR`、`TTBR0_EL1`、页表前两项）
   - `lab10` 断在 `ShellTask`（`SCTLR` 核对 M=0、UART IMSC `0x09000038`）
3. **三项必做对照与溯源**：
   - `lab1` 独立副本将默认标记 `OS-L1` 修改为本组标记（`OS-G02`），保留改前/改后 ELF/BIN 的 SHA-256 哈希、字符串及串口十六进制字节对比；
   - `02-qemu-port` vs `03-qemu-labs` 输入 `topxxx` 实测复现前缀误匹配故障；
   - `01-kp-source` vs `02`/`03` 平台地址、GIC SPI 分组下标偏移、PL011 配置与链接脚本差异分析。
4. **独立环境重建复核**：提交前由非阶段 0 执行者（块 5 汤英琦）在全新目录从 `archives/03-qemu-labs.zip` 解压重建并跑通 `check.py`，留存复核记录。

---

## 3. 本组自主优化与创新设计（报告第 3.2 节 & `S11.png`）

为了兼顾**硬核操作系统原理、严谨的定量对照数据、代码低侵入性以及直接兼容真机上板**，本组采用 **「核心定量优化 + Shell 诊断增强」** 组合方案（全部实现位于 `labs/s11-opt/`）：

### 3.1 核心定量优化：物理定时器由相对重装升级为绝对比较值递增（`CNTP_CVAL_EL0`）

- **问题根因**：
  原版 `lab5`/`lab10` 在 `bsp/timer.c` 和 `kernel/tick/prt_tick.c` 中每次进入时钟中断都写入相对倒计时 `CNTP_TVAL_EL0 = cycle`（`CNTFRQ / OS_TICK_PER_SECOND`），且 `OsTickDispatcher` 每次中断只执行一次 `g_uniTicks++`。由于从硬件到期到 CPU 响应 IRQ、保存现场、进入处理函数之间存在不可忽略的延迟 $\delta$，每次重装都会把 $\delta$ 永久累加到下一次中断周期中，导致实际周期变为 $T + \delta$（官方指导书参考值：1000 Hz 实测 915.92 Hz，本组以实际测量值为准）。
- **本组改进设计**：
  1. 初始化时读取当前硬件计数 `CNTPCT_EL0`，计算首个绝对目标点 `g_nextCompareVal = now + cycle` 并写入 `CNTP_CVAL_EL0`；
  2. 每次 `OsTickDispatcher` 触发时，改为递增绝对比较值 `g_nextCompareVal += cycle` 写回 `CNTP_CVAL_EL0`；
  3. **极端滞后防死锁保护与双计数观测**：当中断延迟跨越多个周期（`g_nextCompareVal <= now`）时，将 `g_nextCompareVal` 推进至 `now` 之后的下一个对齐槽位，防止中断风暴或卡死；同时设置两个独立统计量——`g_missedTicks`（跳过的周期总数）与 `g_skipEvents`（发生跳过的中断次数）。默认保持 `g_uniTicks++` 不盲目补加逻辑 Tick（在报告中明确讨论：虽然下一次硬件触发重新对齐，但逻辑 Tick 仍会落后，以及若补偿逻辑 Tick 对调度/超时的影响）。
- **控制变量对照实验（产出 `evidence/s11-opt/` 与 `S11.png`）**：
  - 固定同一台 Linux 宿主机、相同 QEMU 参数、相同打印量与采样窗口（每轮 10 次累计采样，用末次累计值算频率，保留失败轮次）；
  - 优先完成 **原版 `TVAL` vs 带过期保护的 `CVAL`** 在 **正常负载** 与 **人为延迟** 两种场景下、**1000 Hz / 500 Hz** 各 **10 轮** 的完整对照（普通不带保护的 `CVAL` 作为可选第三组扩展）；
  - 统计并对比：**平均实测频率、相对误差（%）、离散程度（标准差）、累计漂移、跳过周期数（`g_missedTicks`）、跳过中断次数（`g_skipEvents`）及额外开销**，附带可复算的统计脚本，画出对比图放入 `S11.png`。

### 3.2 附加功能增强：Shell 内核诊断命令扩展（`help` & `tstat`）

- 在 `labs/s11-opt/lab10` 的 `kernel/shell/shmsg.c` 中新增两条实用内核命令（同时保留原 `top`、`tick` 精确匹配与 271/272 边界及 `10c` 满载恢复完全通过）：
  - `help`：列出当前内核支持的全部 Shell 命令与用途说明；
  - `tstat`：实时输出系统时钟模式（`CVAL`）、`CNTFRQ`、当前 `g_uniTicks`、自启动以来由 `CNTPCT` 换算的实时平均 Tick 频率、相对目标频率偏差及串口环形缓冲累计丢包数 `dropped`。

---

## 4. 真机上板规划（可选 Bonus，有条件即执行）

当实验室可预约到 **OrangePi KunPeng Pro（Ascend 310B）** 开发板时，由块 1 牵头完成：
1. 将 `CNTP_CVAL_EL0` 定时改进与 `tstat` 命令合入 `labs/04-kp-realboard/lab10/src/`（严格遵守 `docs/references/真机上板指南.pdf` 不覆盖板级驱动文件）；
2. 在宿主机交叉编译并用 `pack_310b_image.py` 生成带三重 SHA-256 校验头的 `miniEuler_310b.img`；
3. 单根 Micro USB 串口传镜像并仅写入 TF 卡 `MB 16` 主内核槽（`seek=32768`），重启点亮后依次演示：`top`、`tick`、`tstat`（记录 48 MHz 物理晶振下的实测频率与误差）、`hwinfo`（EL3 BL31 PSCI）、`bench`、`wdg bite`（真实看门狗冷复位自救）；
4. 录制真机串口与开发板画面补充进 `video/` 与报告附录，演示结束后从 `MB 144` 备槽无损还原原装 openEuler。

---

## 5. 满分交付自检清单

- [ ] `evidence/` 全套真实日志齐备（不含任何 `samples/` 冒充数据）
- [ ] `report/main.pdf` 使用 XeLaTeX 编译三次，无 `??` 警告，无 `\fillin` / `\blankrow` 残留，`config.tex` 已切换为 `\showguidancefalse`
- [ ] 封面保留 `cqu-name.png` 和 `cqu-emblem.png`，填全 6 位成员姓名、学号、班级、教师、日期
- [ ] `S00.png`、`S01.png`、`S02.png`、`S04.png`、`S05.png`、`S06.png`、`S07.png`、`S08.png`、`S10.png`、`S11.png` 全部清晰就位
- [ ] 参考文献 ≥ 5 篇且正文均有对应 `\cite{}` 引用
- [ ] 块 5 在独立新目录完成源码重建复核并记录结果
- [ ] 约 5 分钟讲解视频清晰、音画同步、涵盖现场复现 + 关键路径 + 故障定位 + `S11` 改进
- [ ] 最终压缩包命名为 `操作系统大作业-学号姓名.zip`（含全部 6 位成员学号姓名）
