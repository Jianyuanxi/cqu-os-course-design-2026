# 块 2 任务书：第 1 章（系统设计+架构）+ 第 2.1～2.4 节（lab1/2/4/5）

- **负责人**：刘展硕
- **Git 分支**：`block2-part1`
- **独占修改范围**：
  - `report/sections/02-design.tex`
  - `report/sections/03-architecture.tex`
  - `report/sections/04a-lab1-5.tex`
  - `report/images/S00.png`、`S01.png`、`S02.png`、`S04.png`、`S05.png`

---

## 具体任务清单

1. **撰写第 1 章（`02-design.tex`、`03-architecture.tex`）**：
   - 先读 `02-design.tex`、`03-architecture.tex` 原模板要求，结合 `labs/03-qemu-labs/实验指导书.md` 第 3 节与 `evidence/run-base/virt.txt` 完整填写设计目标、AArch64/QEMU `virt` 平台映射表（对比 `01-kp-source` 与 `03-qemu-labs` 的 RAM/UART/GICD/GICR/中断号差异）、系统总体分层架构图或清晰架构描述，并引用 `\cite{course}`、`\cite{arch}`、`\cite{platform}`。
2. **撰写第 2.1～2.4 节（`04a-lab1-5.tex`）**：
   - **2.1 lab1**：从 `evidence/env.txt` 填实际环境表；从 `evidence/run-base/lab1/` 和 `evidence/lab1-group/` 提取入口 `0x40200000`、LOAD 段、`OsElxState → Start → OsEnterMain → main` 路径、BSS 清零指令、栈顶对齐、以及改组号 `OS-L1` → `OS-G02` 前后的 ELF/BIN 哈希与末尾字节（对比 `02` 的 NUL 与 `03` 的 `0d 0a`）。
   - **2.2 lab2**：追踪 `PRT_Printf → TryPrintf → vsnprintf_s → TryPutc → uart_poll_send`（TXFF 轮询），结合 `evidence/run-base/lab2/serial.uart` 给出四种格式输出、512 个 A 截断为 511 字节、`rc=0` 及 LF 后补 CR 的分析。
   - **2.3 lab4**：追踪 `VBAR_EL1`、`eret` 切 EL0、`VBAR+0x400` 向量入口，结合 `evidence/run-base/lab4/gdb.txt` 与 `serial.uart` 填表说明调用号 `1` 与 `99` 的 `ESR`、`EC=0x15`、`ELR`、`xregs[22]`(x8) 与 `xregs[30]`(x0)，并分析未实现完整用户栈/进程隔离的限制。
   - **2.4 lab5 / 5c**：追踪 `timer.c`、`hwi_init.c`、`OsTickDispatcher`（PPI 30），结合 `evidence/run-base/lab5/` 与 `lab5c/` 的 10 次累计采样数据，**必须使用末次累计增量**（严禁把 10 个数相加）完整写出 `f_obs = ΔN * F / ΔC` 代入过程，对比 1000 Hz 与 500 Hz 的实测频率与偏差，分析相对重装导致的漂移。
3. **制作 5 张清晰证据图（全部基于 `evidence/` 真实记录）**：
   - `report/images/S00.png`：环境版本、手工构建与 ELF 文件头
   - `report/images/S01.png`：lab1 启动断点（`gdb.txt`）与改组号前后串口/哈希对照
   - `report/images/S02.png`：lab2 四种格式输出、换行字节与 511 字节统计
   - `report/images/S04.png`：lab4 GDB 异常现场（ESR/ELR/x8/x0）与两次 SVC 输出
   - `report/images/S05.png`：lab5（1000 Hz）与 lab5c（500 Hz）十次采样与实测频率对照

## 提交前自检

- [ ] 所改 `.tex` 中无任何 `\fillin`、`\blankrow` 残留
- [ ] 所有数据 100% 来自 `evidence/`，未引用 `samples/`
- [ ] `git status` 仅包含本块独占文件，推送 `block2-part1` 并提 PR
