# 块 4 任务书：第 2.8 节（lab10/10c）+ 第 3.1 节（故障现象与定位）

- **负责人**：杨双瑞
- **Git 分支**：`block4-shell-fault`
- **独占修改范围**：
  - `report/sections/04c-lab10.tex`
  - `report/sections/05a-fault.tex`
  - `report/images/S10.png`

---

## 具体任务清单

1. **2.8 串口中断与 Shell（`04c-lab10.tex`）**：
   - 阅读 `labs/03-qemu-labs/lab10/src/main.c`、`bsp/prt_exc.c`、`bsp/pl011.c`、`kernel/shell/shmsg.c` 与 `evidence/run-base/lab10/`、`lab10c/`、`evidence/02-prefix/`；
   - 完整追踪：先建接收信号量 `sem_uart_rx` 再开 UART 中断 → PL011 触发 SPI 33 → `prt_exc.c` 分发 → `pl011.c` 排空 FIFO 入环形缓冲并 Post 信号量 → `ShellTask` Pend 消费、回显、退格编辑与命令派发；
   - 填全 5 行交互与边界测试表：前缀匹配（`02` vs `03` 输入 `topxxx`）、常规命令（`top` 与间隔 `tick`）、编辑与换行（`tox\x08p`、CR/LF/CRLF 共 13 个提示符）、单行长度（271 字节 `unknown command` vs 272 字节 `line too long`）、满队列（`10c` 发 300 字节入队 271 丢 29、`RX error; dropped=29` 后 `top` 恢复）；
   - 在结果分析中清晰区分「行缓冲上限 271」与「272 格环形中断队列留 1 格判满」，说明 `top` 仅展示就绪队列不含 CPU 占用率、两次连续 `tick` 相同的原因、丢字节后重新同步机制，并结合 `evidence/run-base/lab10/gdb.txt` 核对 `ShellTask` 处 `SCTLR` 的 M 位（M=0，未开启 MMU）和 UART IMSC (`0x09000038`)。
2. **3.1 故障现象与定位（`05a-fault.tex`）**：
   - 以本组实测复现的 **`02-qemu-port` Shell 前缀误匹配故障（输入 `topxxx` 误执行 `top`）** 为主线，同时可补充 `01-kp-source` 到 `03-qemu-labs` 的典型移植问题对照（如 GIC SPI 分组下标多减 32、`-nostdlib` 缺 `memset` 等，未动态复现的风险明确标为源码分析）；
   - 填全 4 行排查表（观察到的现象、最小复现方法、定位的函数/代码行、修改与回归），粘贴 `evidence/02-prefix/` 的真实串口对比原文，并明确区分「源码包 03 已有修复」与「本组第 3.2 节自主改进」。
3. **制作 `report/images/S10.png`**：
   - 将 `02` vs `03` `topxxx` 对比、`lab10` 常规交互/编辑/271-272 边界、`lab10c` 满队列丢包与 `top` 恢复、`lab10` GDB 断点结果清晰拼合或排版为高分辨率无损 PNG，标注各块对应的源码版本与输入。

## 提交前自检

- [ ] `04c-lab10.tex` 与 `05a-fault.tex` 无 `\fillin`、`\blankrow` 残留
- [ ] 所有日志均来自 `evidence/run-base/` 与 `evidence/02-prefix/`，未引用 `samples/`
- [ ] `git status` 仅包含本块独占文件，推送 `block4-shell-fault` 并提 PR
