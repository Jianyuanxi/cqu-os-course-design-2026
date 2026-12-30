# S11 独立工程

本目录为 C 初始化的开发起点。A、B 从同一份起点工作，只交回各自负责的文件，不能用整个目录覆盖他人的工作。详见[分工与接口](../../docs/s11/开工必读.md)。

- A 接管 lab5/src、lab10 的 timer.c、prt_tick.c 和已创建的 src/include/s11_tick.h。请保留函数签名、数组顺序、CMake 选项和末行串口格式。
- B 接管 lab10 的 shmsg.c 和 tools/test_shell.py。测试脚本以 ELF 路径为参数，stdout 只输出真实串口，失败返回非零。
- C 保管其余工具及正式实验结果。C 初始副本的四项回归只验证原版构建，不代表优化完成。

## C 的复现步骤

在 Ubuntu 或 WSL 的本目录运行。需要 Python 3.10+、Bash、CMake、Make、AArch64 Linux GNU GCC 和 Binutils、qemu-system-aarch64。保留仓库目录层级，临时构建放在 Linux 临时目录。仅使用 Python 标准库。

1. 用 `python3 -B tools/test_protocol.py` 检查解析、矩阵和复算逻辑。测试数据只在临时目录存在。
2. 收齐 A、B 文件和自测记录，确认两人停止写入与运行测试。关闭本项目其他计时任务后执行 `python3 -B tools/run_s11.py --frozen`。不要在同一机器启动多份。缺交付时会提前退出。
3. 程序输出本轮归档目录，位于仓库 evidence/s11-opt 下，以 UTC 时间命名。先在干净副本运行官方四项回归和 B 的专测，再按模式、频率、延迟分别构建 8 个镜像，每个镜像运行 10 次。每轮独立启动 QEMU，奇偶轮交换策略顺序。失败保留原记录，修复后新开一次，不跨目录合并。
4. 在单次归档目录执行 `python3 -B recompute.py .` 可仅凭 .uart 与 .status 重算 results.json。退出码非零表示存在失败或缺失。manifest.json 记录来源和工具版本，各构建目录的 build.json 记录选项与 ELF 哈希。工作目录是临时路径，原始源码位置见 origin。

频率按末次 ticks × CNTFRQ / cycles 计算。error_pct 为带符号相对误差，max_abs_error_pct 为最大绝对百分比误差，sd_hz 为样本标准差。drift_ms 为窗口经过时间减去逻辑 Tick 折算时间，正值表示逻辑时间落后。汇总按成功轮计算，跳槽、事件、注入次数为总数，TVAL 跳槽统计不适用。ELF 字节数只反映文件大小，不代表运行开销。
