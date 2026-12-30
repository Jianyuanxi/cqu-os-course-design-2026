# S11-B Shell

从这里启动即认领 B。先读[根规范](../../../AGENTS.md)及其块 1 背景文档，再读[开工必读](../开工必读.md)。只改 shmsg.c 和 tools/test_shell.py。

1. C 移交后按固定头文件开发。help 列出 top、tick、help、tstat 的用途。tstat 打印模式、CNTFRQ、目标频率、Tick、实测频率、相对偏差、missed、events、dropped。按快照算频率，处理零窗口、符号、乘法溢出和内核打印格式限制。
2. 测试精确匹配、helpx、tstatx、空行、连续两次 tstat 和错误后 top 恢复。保留原编辑、换行、271/272 字节和满载恢复逻辑。检查实际字段和数值关系，不能只匹配串口回显。
3. A 未完成时可在私有临时副本用桩联调，注明未实测，桩不得进入交付。A 就绪后以真实 ELF 跑专测再交接；若受阻说明原因，交 C 复验。
