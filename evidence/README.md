# evidence/ — 全组唯一数据真源目录

本目录存放由阶段 0 在统一 Linux/WSL2 环境中跑出的全部真实实验证据。**块 2～6 智能体只读引用本目录，严禁改写本目录已有文件，严禁引用 `labs/03-qemu-labs/samples/` 里的参考日志冒充本组数据。**

| 子目录/文件 | 来源 | 内容说明 |
|---|---|---|
| `env.txt` | 块 1（阶段 0） | 宿主机系统、各工具版本、`archives/0*.zip` 的 SHA-256 |
| `run-base/` | 块 1（阶段 0） | `labs/03-qemu-labs` 跑通 12 项 PASS + 4 个 GDB 断点的完整文本日志与 `virt.txt` |
| `lab1-group/` | 块 1（阶段 0） | `lab1` 将 `OS-L1` 改为 `OS-G02` 前后的哈希、字符串与十六进制串口字节 |
| `02-prefix/` | 块 1（阶段 0） | `labs/02-qemu-port` 与 `03` 输入 `topxxx` 的原始串口对比 |
| `s11-opt/` | 块 1（阶段 1） | `CNTP_CVAL_EL0` 改前/改后 10 轮定量数据与 `tstat` 交互日志 |
| `recheck/` | 块 5 | 独立新目录从 `archives/03-qemu-labs.zip` 解压重建复核记录 |
