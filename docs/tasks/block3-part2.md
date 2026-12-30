# 块 3 任务书：第 2.5～2.7 节（lab6 / lab7 / lab8）

- **负责人**：李旺盛
- **Git 分支**：`block3-part2`
- **独占修改范围**：
  - `report/sections/04b-lab6-8.tex`
  - `report/images/S06.png`、`S07.png`、`S08.png`

---

## 具体任务清单

1. **2.5 任务创建与调度（lab6 / 6c）**：
   - 阅读 `labs/03-qemu-labs/lab6/src/kernel/task/prt_task_init.c`、`prt_task.c`、`kernel/sched/prt_sched_single.c` 与 `evidence/run-base/lab6/`、`lab6c/`；
   - 讲清 `OsTskContextInit` 伪造初始现场、`PRT_TaskCreate → PRT_TaskResume → OsActivate` 状态流转与 `OsTaskExit` 退出的调度过程；
   - 填全 30/35 与 35/30 优先级交换对照表（区分 `Test1Task` 启动提示与实际 `task 1/2 run` 计数、退出顺序与 Idle 63）；
   - 客观说明本对照实验不能证明同优先级时间片轮转、延时（`PRT_TaskDelay` 未实现）或退出资源完整回收。
2. **2.6 信号量与同步（lab7 / 7c）**：
   - 阅读 `labs/03-qemu-labs/lab7/src/kernel/sem/prt_sem.c`、`include/prt_sem.h` 与 `evidence/run-base/lab7/`、`lab7c/`；
   - 清晰列出初值 `0`（P 进入 → V 进入 → P 返回 → task2 退出 → V 返回）与初值 `1`（P 进入 → P 返回 → task2 退出 → V 进入 → V 返回）的事件时序，并结合 `OsSemPendListPut`/`OsSemPendListGet` 与抢占规则解释为何高优先级 P 可能先于 V 返回；
   - 填全独立探测错误码表（空信号量等待 0：`0x02000705`；等待 5：`0x02000712`；非法句柄：`0x02000702`；后续 Post+Pend 出现 `probe reuse OK`），对照 `prt_sem.h` 写出宏名，并解释为何必须先拒绝不支持的有限等待再动等待队列。
3. **2.7 分页内存管理（lab8）**：
   - 阅读 `labs/03-qemu-labs/lab8/src/bsp/start.S`、`bsp/mmu.c`、`aarch64-kp.ld` 与 `evidence/run-base/lab8/gdb.txt`、`serial.uart`；
   - 填全 3 段地址映射表（`0x40200000` 16 MiB 普通缓存 L2 块、`0x08000000` 16 MiB Device-nGnRnE L2 块、`0x09000000` 4 KiB Device-nGnRnE L3 页），说明 4 KiB 翻译粒度与 L2 块（2 MiB）/ L3 页（4 KiB）区别及 `mmu_init` 失败停在 `OsEnterReset` 的路径；
   - 交叉核对 GDB 与串口输出的 `TTBR0`、`SCTLR`（M/C/I 三位，掩码 `0x1005`）、`TCR`、`MAIR` 以及 `AT S1E1R` 四次地址转换（3 个正例 + `0x09001000` 负例 `PAR` F=1）；
   - 明确说明为何不能据此证明高半区映射，并对比 `lab8` 与 `lab10` 启动时 MMU 的差异（`lab10` 关闭了 MMU）。
4. **制作 3 张清晰证据图（全部基于 `evidence/run-base/` 真实记录）**：
   - `report/images/S06.png`：lab6 与 lab6c 任务执行顺序、退出与 Idle 对比
   - `report/images/S07.png`：lab7 与 lab7c 的 P/V 时序、错误码与 `probe reuse OK`
   - `report/images/S08.png`：lab8 GDB 寄存器/页表前两项 + 串口四组 `AT S1E1R` 转换结果

## 提交前自检

- [ ] `04b-lab6-8.tex` 中无任何 `\fillin`、`\blankrow` 残留
- [ ] 所有寄存器值、错误码、串口输出 100% 来自 `evidence/run-base/`，未引用 `samples/`
- [ ] `git status` 仅包含本块独占文件，推送 `block3-part2` 并提 PR
