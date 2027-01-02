# miniEuler 图形桌面与扩展内核

本目录整合组员提供的 lab10 扩展和浏览器桌面。两份同名编号压缩包内容相同，只引入一份源码。桌面运行在宿主浏览器，Python 服务将操作通过模拟串口发送给 QEMU 中的 AArch64 内核。服务只监听本机回环地址。

## 启动

在仓库根目录执行。Windows 需要 Python 3 和 WSL Ubuntu，Linux 可直接用 python3。Linux 环境需要 Python 3、CMake、Make、aarch64-linux-gnu-gcc 和 qemu-system-aarch64。

```powershell
python labs/05-desktop/run.py
```

打开终端打印的完整 http://127.0.0.1 地址。默认创建 /Desktop。刷新网页可继续使用原会话，按 Ctrl+C 关闭虚拟机后文件清空。请勿存放要保留的资料。

## 演示顺序

1. 打开文件管理器和终端，输入 `cd Desktop`、`touch note`，观察路径和文件列表。点击文件管理器的根目录，再用 `pwd` 验证回到 /。
2. 在编辑器打开 /Desktop/note，保存文本，再执行 `cat /Desktop/note`。编辑器保留未保存修改时，用终端执行 `append /Desktop/note hello`，再次保存应提示冲突。单文件上限 4096 字节。
3. 在任务管理器创建任务、调整优先级并结束任务。查看堆用量和 MMU 页面权限。终端可用 `help`、`top`、`tick`、`tree`。

## 复验

在仓库根目录运行 `python labs/05-desktop/run.py --check`。脚本在临时目录分别构建普通 Shell、调度测试和桌面镜像，检查调度、信号量、互斥锁优先级继承、任务栈回收、动态堆、MMU、分层 RAM 文件系统及串口同步。成功时最后出现 `PASS Desktop` 开头的一行。

浏览器回归另需 Node.js、Playwright 和 Chromium。在全新桌面会话中另开终端执行 `node labs/05-desktop/desktop/smoke.cjs URL`，把 URL 换成本次打印的完整地址。可用 PLAYWRIGHT_PATH 指定 Playwright 模块，CHROME_PATH 指定浏览器可执行文件。测试会在本次虚拟机创建和删除临时任务、文件。

## 可用于报告的扩展说明

小组在独立的 QEMU 实验镜像中实现了任务动态管理、互斥锁优先级继承、动态堆分配与分层内存文件系统。优先级反转测试中，持锁任务的优先级由 40 提升到 5，释放后恢复为 40。连续回收 100 次任务栈后，堆占用恢复至测试前的 20560 字节。浏览器桌面通过串口访问内核，终端与文件管理器共享工作目录，编辑器能检测并阻止冲突覆盖。浏览器回归覆盖桌面和窄屏视口，验证了 4096 字节保存、4097 字节拒绝和刷新后内容保留。

这些结果仅对应本目录的镜像。S11 的 CVAL 定时优化和 80 轮统计沿用原实验镜像。真机演示另见 04-kp-realboard。这里没有实现板载原生显示、磁盘持久化或桌面壁纸区域的文件图标映射。
