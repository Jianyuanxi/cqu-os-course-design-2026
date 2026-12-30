#import "@preview/ori:0.2.5": *

#let font = (
  main: "Source Han Serif",
  mono: "Maple Mono NF",
  cjk: "Noto Serif CJK SC",
  emph-cjk: "KaiTi",
  math: "New Computer Modern Math",
  math-cjk: "Noto Serif CJK SC",
)

#set heading(numbering: numbly("{1:一}、", default: "1.1  "))
#set math.equation(numbering: "(1)")

#show: ori.with(
  title: "miniEuler 真机上板指南",
  author: "Morethan",
  subject: "操作系统课程实验 · OrangePi KunPeng Pro (Ascend 310B) Bonus",
  semester: "2026 秋",
  date: datetime.today(),
  media: "screen",
  font: font,
  theme: "light",
  maketitle: true,
  makeoutline: true,
)

#note-block[
  *本手册的定位*：课程常规实验（`lab1`–`lab10`）全部在本地 QEMU 仿真环境中完成与提交。当你已经通过 `lab10` 本地验收、想亲眼看到自己写的 `miniEuler` 内核脱离模拟器在真实国产 ARM64 硅片上裸机点亮时，请按本手册完成准备后联系助教预约上板。

  *硬件需求极简*：仅需开发板本体、Type-C 供电线以及一根 *Micro USB 数据线*（接板载调试串口 `UART0`），*无需任何 40-pin 排针外设、额外的 USB-TTL 模块、网线或 TF 读卡器*。
]

#important-block[
  *全文双终端操作约定（敲命令前先看标签，切勿混用！）*：
  上板过程涉及两台独立的 Linux 机器，请全程*同时开两个宿主机终端窗口*：
  + *【宿主机（窗口 2）】*：你自己电脑的本地终端。用于 QEMU 准入测试、交叉编译与打包镜像、向串口推送镜像文件，或（有读卡器时）读写 TF 卡。
  + *【开发板串口（窗口 1，`screen` 内）】*：在窗口 1 执行 `screen -S kp /dev/ttyACM0 115200` 后，整个窗口直连开发板的 `UART0`。板子跑原装系统时这里是*板载 openEuler*；烧录重启后这里是*你的 `miniEuler # `*。

  *绝对不要把【开发板串口】的 `/dev/mmcblk1` 命令敲在【宿主机】里，也不要把【宿主机】的 `cmake`/`screen` 命令敲在串口里！*
]

= 上板前准备与安全性检查

真机调试机时有限，且烧录操作会直接写 TF 卡底层扇区。在触碰物理开发板之前，先在*【宿主机】*完成本地 QEMU 准入验收，并读清安全红线。

== 本地 QEMU 准入验收标准（【宿主机】）

在*【宿主机】*的 `03-qemu-labs/` 目录下运行自动验收脚本，确认 `lab10` 与对照用例 `10c` 全部通过：

```bash
# 【宿主机】
cd 03-qemu-labs
python3 tools/check.py 10 10c
```

满足下述全部条件后，方可进入真机上板环节：

#figure(
  three-line-table[
    | 检查项 | 本地 QEMU 验收现象 | 未通过的典型后果 |
    | ------ | ------------------ | ---------------- |
    | 基础提示符与任务 | 启动打印横幅与 `miniEuler # `；`top` 输出 `Total 2 tasks`（Prio `9` 与 `63`，栈 `4096`） | 上板后可能卡死在初始化或无法进入调度 |
    | 硬件定时中断 | 间隔 0.25 s 两次 `tick` 递增，且 `lab5` 实测接近 `1000 Hz` | 真机上时钟中断不触发，看门狗兜底喂狗失效 |
    | 命令精确匹配与编辑 | `topxxx` 返回 `unknown command`；退格、空回车、`CR`/`LF`/`CRLF` 均正常 | 串口终端按键换行符差异（常见 `\r`）导致命令无响应 |
    | 缓冲区边界与抗压 | 271 字符正常、272 字符提示 `line too long`；`10c` 满环后输出 `RX error; dropped=29` 且 `top` 可恢复 | 串口连续输入或粘贴字符时踩坏内核栈 |
  ],
  caption: "上板前本地 QEMU 必须通过的检查项",
) <precheck-table>

== 真机烧录安全红线

#caution-block[
  真机操作直接读写 TF 卡底层扇区，请严格遵守以下四条红线：
  + *禁止直接刷写原始 QEMU ELF 或未封装的 `.bin`*：必须链接到真机物理地址 `0x29000000`，开头包含 64 字节 ARM64 `Image` 头，并经过 `pack_310b_image.py` 封装 `uimage` 校验头。
  + *禁止触碰 `MB 16` 以外的引导槽与分区*：烧录只允许写入 `seek=32768`（16 MiB 主内核槽，约 171 KiB）。*绝对不要*覆写 `MB 56`（设备树 DTB）、`MB 60`（带华为 CMS 签名的 TEE 镜像）、`MB 144`（原装内核备槽）以及 `MB 800` 之后的 ext4 根分区。
  + *禁止将 `01-kp-source` 原版代码直接烧录*：原版存在双串口分流（Shell 绑在 40-pin 的 `UART2`，仅插 Micro USB 无法输入）、GIC SPI 分组偏移错误、PL011 误开奇校验、未关闭硬件看门狗导致 20 秒反复重启等缺陷。
  + *任何 `dd` 命令执行前都必须先用 `lsblk` 核对设备名*：区分清楚板内 TF 卡（通常 `/dev/mmcblk1`）与宿主机读卡器（通常 `/dev/sdX`），切勿误写宿主机系统盘。
]

= 上板原理

理解 OrangePi KunPeng Pro 的底层启动链，才能明白为什么 `miniEuler` 可以在*不依赖华为签名私钥、不需要专用图形烧录软件*的情况下，仅凭一条 `dd` 命令就直接在真机裸机启动，并且随时能 3 秒无损还原回原装 openEuler。

== Ascend 310B 硬件启动链

OrangePi KunPeng Pro 核心芯片为昇腾 *Ascend 310B（Hi1910B）*，内置 4 核 TaishanV200M（ARMv8-A 64 位）与板载 32 MB SPI Flash。当拨码开关拨向 TF 卡启动模式（`BOOT1=右, BOOT2=右`）上电后，芯片按如下链路逐级引导：

```
板载 32MB SPI Flash (不可改/无需改)
  └─> hboot1_a ─> hboot1_b (开 SBSA 硬件看门狗, 初始化 LPDDR)
        └─> ARM Trusted Firmware (BL1 ─> BL2 ─> BL31 常驻 EL3)
              └─> hboot2 (UEFI 引导程序，串口倒计时 1s 自动从 SD 启动)
                    ├─> 1. 读 TF 卡 MB 60 (sector 122880): TEE 镜像 (CMS 验签，保持原样)
                    ├─> 2. 读 TF 卡 MB 16 (sector 32768) : 主 Kernel uimage (仅 SHA-256 校验!)
                    ├─> 3. 读 TF 卡 MB 56 (sector 114688): 设备树 dt.img (仅 SHA-256 校验)
                    └─> 4. 将 Kernel body 加载到物理地址 0x29000000，CPU0 以 EL2 跳转执行
```

#important-block[
  *能自由运行自研 OS 的核心原因*：实测表明，`hboot2` 仅对 `MB 60` 的安全世界 TEE 镜像做 RSA/CMS 签名验证；而对 `MB 16` 的内核槽，虽然存在一个 `0x2100` 字节的封装头，但其安全字段全零，*只校验三处明文 SHA-256 摘要*。因此，只要保留原卡上的 TEE 与 DTB 不动，把我们编译出的 `miniEuler.bin` 加上 64 字节标准 ARM64 `Image` 头并重算三处 SHA-256 封装，UEFI 就会将其当作合法内核直接载入 `0x29000000` 并移交控制权。
]

== TF 卡底层扇区布局与 `uimage` 封装格式

原装 64 GB TF 卡仅在 800 MiB 处划分了一个 GPT 分区（`/dev/mmcblk1p1`，openEuler ext4 根文件系统），*前 800 MiB 全部是无文件系统的裸扇区主备引导槽*：

#figure(
  three-line-table[
    | 偏移 (MiB) | 起始扇区 (`bs=512`) | 槽位用途 | 校验方式 | 本实验操作 |
    | ---------- | ------------------- | -------- | -------- | ---------- |
    | `16` | `32768` | *主 Kernel `uimage` 槽*（窗口 30 MiB） | 纯 SHA-256 | *写入 `miniEuler_310b.img`* |
    | `56` | `114688` | 主设备树 `dt.img` | 纯 SHA-256 | 保持不动 |
    | `60` | `122880` | 主 TEE 安全镜像 | CMS 验签 | 保持不动 |
    | `144` | `294912` | *备 Kernel `uimage` 槽*（与原主槽完全一致） | 纯 SHA-256 | *保持不动，用于一键还原* |
    | `184` / `188` | `376832` / `385024` | 备 DTB / 备 TEE | 同主槽 | 保持不动 |
    | `800` | `1638400` | `/dev/mmcblk1p1`（openEuler ext4 `/`） | 文件系统 | 保持不动 |
  ],
  caption: "OrangePi KunPeng Pro TF 卡实测扇区布局",
) <sdcard-layout>

主槽 `MB 16` 处存放的 `uimage` 封装结构由 `04-kp-realboard/tools/pack_310b_image.py` 自动生成：

- *`0x0000 .. 0x1FFF`（8 KiB 外层头）*：以魔数 `AA 55 AA 55` 开头，`+0x0040` 为负载区 SHA-256，`+0x0474` 为负载偏移 `0x2000`，`+0x0478` 为负载长度，`+0x0560` 为前 `0x560` 字节的头部自校验 SHA-256，`+0x0588` 为总长度，`0x0600..0x1FFF` 填零。
- *`0x2000 .. 0x20FF`（256 B `uimage` 子头）*：以 `"uimage\0"` 开头，`+0x2018` 为内核正文 `body` 的 SHA-256，`+0x2058` 为偏移 `0x100`，`+0x205C` 为正文长度（512 字节对齐）。
- *`0x2100 ..`（内核正文 `body`）*：即我们链接生成的 `miniEuler.bin`。其最前面 64 字节（`start.S` 中的 `_arm64_image_hdr`）为标准 ARM64 Linux `Image` 头：偏移 `0x00` 是跳转指令 `b OsElxState`，偏移 `0x08` 为 `text_offset = 0`，偏移 `0x38` 放置魔数 `"ARM\x64"`。

== QEMU `virt` 与 KunPeng Pro 真机硬件差异

从 `03-qemu-labs/lab10` 迁移到 `04-kp-realboard/lab10` 的全部 BSP 适配都严格对应下表中的实测硬件差异：

#figure(
  three-line-table[
    | 硬件子系统 | QEMU `virt` (`03-qemu-labs`) | OrangePi KunPeng Pro (`04-kp-realboard`) | 适配要点 |
    | ---------- | ---------------------------- | ---------------------------------------- | -------- |
    | 加载物理地址 | `0x40200000`（`-kernel` 装载 ELF） | `0x29000000`（UEFI 装载裸 `Image`） | 修改 `aarch64-kp.ld` 并加 64 B `ARMd` 头 |
    | 调试与 Shell 串口 | PL011 `0x09000000`（IRQ `33`） | Micro USB `UART0` `0xC4010000`（SPI `201`） | 保留 UEFI 配好的 115200 8N1，仅清/开中断 |
    | GICv3 中断控制器 | `GICD=0x08000000`，`GICR=+0xa0000`（stride `0x20000`） | `GICD=0xD0000000`，`GICR=+0x100000`（stride `0x40000`） | 显式写 `GICD_IROUTER[201]=0` 路由到 CPU0 |
    | GICv3 系统寄存器 | 启动即默认可用 | 需在 EL2 开 `ICC_SRE_EL2 \|= 0xf`；UEFI 可能开 split EOI | 降级前写 `ICC_SRE_EL2`，EL1 写 `ICC_CTLR_EL1=0` |
    | 系统时钟晶振 | `62.5 MHz`（软件模拟） | `48.0 MHz`（物理晶振，PPI `30`） | 显式设 PPI `30` 优先级为 `0` |
    | 硬件看门狗 | 无 | SBSA 通用看门狗（`0xC42E0000` 控制 / `0xC42F0000` 喂狗） | `hboot1` 默认以 10 s 阶段开启，内核入口须关闭或定时喂狗 |
  ],
  caption: "QEMU 仿真环境与真机硬件差异对照表",
) <hw-diff-table>

= 基于原理的上板操作

整个上板过程严格遵循“*宿主机造镜像 → 串口连板子 → 传镜像并写槽 → 重启点亮*”的线性顺序，总览如下：

```
【宿主机 · 窗口 2】                          【开发板串口 · 窗口 1 (screen)】
  3.1 合入修改(可选) + 交叉编译 + 打包
      产出 out/lab10/miniEuler_310b.img
                     │
                     ▼
  3.2 打开 screen -S kp /dev/ttyACM0 115200 ──> 通电启动原装 openEuler，登录确认 /dev/mmcblk1
                     │
                     ▼
  3.3 烧录二选一：
      · 方式 A（无读卡器，推荐）：经串口将 16.5 KB 编码镜像发到板子 ──> 板内校验、备份、dd 写入 MB 16、reboot
      · 方式 B（有 TF 读卡器） ：板子 poweroff 后拔卡插电脑，直接在【宿主机】dd 写入 MB 16 再插回上电
```

真机工程位于工作区的 `04-kp-realboard/` 目录，结构如下：

```
04-kp-realboard/
├── guide.typ                           # 本上板教程源码
├── tools/
│   ├── kp310b.cmake                    # 自动适配宿主机交叉编译链与板端原生 gcc
│   ├── memory.c                        # -nostdlib 下的 memset 实现
│   ├── pack_310b_image.py              # Ascend 310B uimage 打包与三处 SHA-256 校验脚本
│   └── ascend310b_uimage_hdr.bin       # 已从真机提取的 0x2100 字节模板头
└── lab10/src/                          # 完整适配真机且内置 Bonus 命令的 miniEuler 工程
```

== 第一步：在宿主机编译并打包真机镜像（【宿主机 · 窗口 2】）

你在本地做 QEMU 实验时已经装好了 `cmake` 与 `aarch64-linux-gnu-gcc`，因此*本步全部在【宿主机（窗口 2）】一口气完成，不需要把整个源码目录拷到开发板上*。

=== 1. 合入自己的内核修改（可选）

如果你只打算先验证标准 `lab10` 上板效果，直接跳过这一小节即可。

如果你在 `03-qemu-labs/lab10` 中对调度器、信号量或 Shell 命令做了个性化修改，请将其合入 `04-kp-realboard/lab10/src/`：
- *可以合入的目录*：`kernel/task/`、`kernel/sched/`、`kernel/sem/` 以及 `kernel/shell/shmsg.c` 中的自定义命令分支。
- *不要覆盖的文件*：`aarch64-kp.ld`、`include/cpu_config.h`、`bsp/start.S`、`bsp/prt_exc.c`（含中断后延迟调度与 GICv3 EOI 修复）、`bsp/hwi_init.c`、`bsp/pl011.c`、`bsp/print.c`、`bsp/board_bonus.c`、`kernel/tick/prt_tick.c` 中的看门狗逻辑，以及 `main.c` 中的看门狗关闭和 PPI 优先级设置。

=== 2. 交叉编译并静态核验

在*【宿主机（窗口 2）】*进入 `04-kp-realboard/` 目录执行编译：

```bash
# 【宿主机 · 窗口 2】
cd 04-kp-realboard
cmake -S lab10/src -B out/lab10
cmake --build out/lab10 -j4
```

*静态核验*（确认入口确为真机物理地址 `0x29000000`，且 `miniEuler.bin` 偏移 `0x38` 处出现 `ARMd` 魔数）：

```bash
# 【宿主机 · 窗口 2】
readelf -h out/lab10/miniEuler.elf | grep -E '入口点|Entry'
hexdump -C out/lab10/miniEuler.bin | head -n 4
```

正确输出应看到 `Entry point address: 0x29000000`，且前 64 字节为：

```text
00000000  10 00 00 14 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000010  00 00 00 01 00 00 00 00  0a 00 00 00 00 00 00 00  |................|
00000020  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000030  00 00 00 00 00 00 00 00  41 52 4d 64 00 00 00 00  |........ARMd....|
```

=== 3. 打包成 Ascend 310B 可引导镜像

仍在*【宿主机（窗口 2）】*运行打包脚本，套上 `AA55AA55` + `uimage` 校验头：

```bash
# 【宿主机 · 窗口 2】
python3 tools/pack_310b_image.py \
  --template tools/ascend310b_uimage_hdr.bin \
  --input out/lab10/miniEuler.bin \
  --output out/lab10/miniEuler_310b.img
```

脚本会自动验算全部三处 SHA-256，打印类似如下结果即表示镜像就绪：
`Packed out/lab10/miniEuler.bin (166148 B) -> out/lab10/miniEuler_310b.img (174848 B, 341 sectors)`。

#note-block[
  *补充（如果当前电脑没装交叉编译器怎么办？）*：板载原装 openEuler 预装了原生 `gcc 10.3.1` 与 `cmake 3.22`。若你在另一台未装 `aarch64-linux-gnu-gcc` 的电脑上操作，可在完成第二步连上板子后，用*U 盘*（插开发板 USB-A 口并 `mount`）或*网线*（`scp -r 04-kp-realboard root@<板子IP>:/root/`）把整个目录传到板子，再在【开发板串口】执行上面同样的 `cmake`、`cmake --build` 与 `pack_310b_image.py`，然后直接跳到第三步方式 A 的第 4 步烧录。
]

== 第二步：连接串口并登录原装 openEuler（【窗口 1】）

镜像已经在宿主机准备好，现在把开发板连上电脑、验明串口和原装系统状态：

+ *【宿主机 · 窗口 1】接入 Micro USB 数据线并打开 `screen`*：先确认串口设备出现（通常 `/dev/ttyACM0`），再用 `-S kp` 打开名为 `kp` 的会话（波特率 `115200`，8N1，无流控）：
  ```bash
  # 【宿主机 · 窗口 1】
  ls -l /dev/ttyACM*
  # 若当前用户不在 uucp/dialout 组，临时放行串口权限
  # 可以使用 id username 来查看是否在 uucp 组
  sudo setfacl -m u:$USER:rw /dev/ttyACM0
  screen -S kp /dev/ttyACM0 115200
  ```
  *(进入 `screen` 后，窗口 1 就成为【开发板串口】；后续请始终保持窗口 1 打开，所有【宿主机】命令都在窗口 2 执行。如需退出 `screen`，依次按 `Ctrl-A`、`k`、`y`。)*
+ *接通 Type-C 电源并登录*：约 15 秒后窗口 1 停在 openEuler 登录提示符（若画面静止可轻敲一下回车），使用默认账号 `root`、密码 `openEuler` 登录。
+ *【开发板串口 · 窗口 1】核对硬件与 TF 卡设备名*：
  ```bash
  # 【开发板串口 · 窗口 1】登录原装 openEuler 后执行
  uname -a
  lscpu | head -n 15
  lsblk
  ```
  确认 `lsblk` 中 64 GB TF 卡的整盘设备名（通常为 `/dev/mmcblk1`，下挂唯一分区 `/dev/mmcblk1p1` 在 `/`；若显示为 `mmcblk0` 请在后续命令中对应替换）。

== 第三步：将镜像烧录到 TF 卡（二选一）

下面根据你手头是否有 TF 读卡器，*二选一*执行。

=== 方式 A：直接通过 Micro USB 串口传镜像并在板内烧录（推荐，无需读卡器/网线）

`miniEuler_310b.img` 大小约 171 KiB，经 `gzip` 压缩再 `base64` 文本编码后仅约 *16.5 KiB（约 220 行纯 ASCII 文本）*。直接通过你已经打开的 `screen -S kp` 会话按行推送，约 *5 秒* 就能把镜像完好传进开发板，全程不需要拔插 TF 卡、不需要网线、也不需要读卡器。

#warning-block[
  *双窗口配合要点*：
  + 第 1、3 步在*【宿主机 · 窗口 2】*敲；第 2、4 步在*【开发板串口 · 窗口 1】*敲。
  + 第 3 步使用*逐行限速*（每行间隔 `0.02` 秒）推送，避免 115200 波特无硬件流控的串口 FIFO 溢出丢字节；不要直接 `cat > /dev/ttyACM0`（会被 `screen` 占用报错），也不要一次整块 `paste` 16 KB。
]

+ *【宿主机 · 窗口 2】生成文本编码文件并记下校验值*：
  ```bash
  # 【宿主机 · 窗口 2】在 04-kp-realboard/ 目录下执行
  sha256sum out/lab10/miniEuler_310b.img
  gzip -c out/lab10/miniEuler_310b.img | base64 > /tmp/miniEuler_310b.b64
  ```
+ *【开发板串口 · 窗口 1】启动接收命令*（敲完回车后，串口会出现 `>` 等待接收，此时先不要在窗口 1 敲任何键）：
  ```bash
  # 【开发板串口 · 窗口 1】
  base64 -d <<'EOF' | gunzip > /root/miniEuler_310b.img && sha256sum /root/miniEuler_310b.img
  ```
+ *【宿主机 · 窗口 2】经 `screen` 逐行发送并自动结束*（约 5 秒完成；窗口 1 会滚过 220 行 base64 文本，随后自动退出 `>` 并打印出板端文件的 `sha256sum`）：
  ```bash
  # 【宿主机 · 窗口 2】
  while IFS= read -r line; do
    screen -S kp -X stuff "${line}"$'\n'
    sleep 0.02
  done < /tmp/miniEuler_310b.b64
  screen -S kp -X stuff $'EOF\n'
  ```
  *核对窗口 1 打印出的 SHA-256 与第 1 步宿主机输出完全一致*后再执行下一步！（若卡在 `>` 或哈希不一致，在窗口 1 按 `Ctrl-C` 取消，把上面的 `sleep 0.02` 调大到 `0.04` 重试第 2–3 步。）

  #tip-block[
    *替代传输方式*：如果开发板正好插了网线且和电脑在同一局域网，或者手边有 U 盘，完全可以用 `scp out/lab10/miniEuler_310b.img root@<板子IP>:/root/` 或 U 盘拷到 `/root/miniEuler_310b.img`，直接跳过上述第 1–3 步。
  ]

+ *【开发板串口 · 窗口 1】备份原装内核、写入 `MB 16` 并重启*：
  ```bash
  # 【开发板串口 · 窗口 1】以下全部在板载 openEuler 中执行
  # 1. 首次烧录前备份原装 30 MiB 内核到 /root/orig_Image.bin（已有可跳过；备槽 MB 144 亦保留原装副本）
  dd if=/dev/mmcblk1 bs=512 skip=32768 count=61440 of=/root/orig_Image.bin status=progress

  # 2. 仅覆写主内核槽 MB 16 (sector 32768)，约 171 KiB，不到 0.1 秒完成
  dd if=/root/miniEuler_310b.img of=/dev/mmcblk1 bs=512 seek=32768 conv=fsync
  sync

  # 3. 重启进入自研 miniEuler！（保持窗口 1 打开，直接观察点亮过程）
  reboot
  ```

=== 方式 B：通过宿主机 TF 读卡器烧录（有读卡器场景）

如果你手头有 TF 读卡器，可以跳过串口传文件，直接把 TF 卡插到电脑上写入：

+ 先在*【开发板串口 · 窗口 1】*执行 `poweroff` 安全关机；等板子完全关停后拔掉 Type-C 电源，弹出 TF 卡插入电脑读卡器。
+ 在*【宿主机 · 窗口 2】*用 `lsblk` 核对读卡器对应的*整盘设备名*（USB 读卡器通常为 `/dev/sdX`，笔记本内置卡槽通常为 `/dev/mmcblk0`，*不要带分区号 `1` 或 `p1`*），备份并写入 `MB 16`：
  ```bash
  # 【宿主机 · 窗口 2】务必先核对 lsblk 盘符，切勿写错宿主机系统盘！
  lsblk

  # （可选）首次烧录前先在宿主机留一份 30 MiB 原装内核备份
  sudo dd if=/dev/sdX bs=512 skip=32768 count=61440 of=orig_Image.bin status=progress

  # 仅覆写主内核槽 MB 16 (sector 32768)
  sudo dd if=out/lab10/miniEuler_310b.img of=/dev/sdX bs=512 seek=32768 conv=fsync
  sync
  ```
+ 弹出 TF 卡插回开发板，确认*【窗口 1】*的 `screen -S kp /dev/ttyACM0 115200` 保持打开，再接通 Type-C 电源启动。

#tip-block[
  *进阶小技巧（制作 200 MiB 专用裸机体验卡，【宿主机】）*：若有多余的 1 GB/8 GB 闲置小容量 TF 卡，想完全不动 64 GB 原装 openEuler 卡，只需用读卡器从原装卡截取前 200 MiB（包含 DTB 与已签名 TEE，不含 58 GB ext4 分区）：
  ```bash
  # 【宿主机】
  sudo dd if=/dev/sdOrig of=kp_base_200m.img bs=1M count=200 status=progress
  dd if=out/lab10/miniEuler_310b.img of=kp_base_200m.img bs=512 seek=32768 conv=notrunc
  sudo dd if=kp_base_200m.img of=/dev/sdSpare bs=4M status=progress conv=fsync
  ```
  刷入任意空卡即可独立裸机启动 `miniEuler`。
]

= 体验你的操作系统与真机 Bonus 彩蛋

本章所有交互命令全部在*【开发板串口 · 窗口 1（`screen` 内）】*输入。

重启或重新上电后保持窗口 1 打开，约 3 秒内你会看到 `hboot1` → `ATF BL31` → `hboot2 UEFI` 完成装载并打印 `jump kernel(...)`，紧接着屏幕瞬间刷出你自己编译的 `miniEuler` 横幅与提示符：

```text
            _       _ _____      _             _             _   _ _   _ _   _
  _ __ ___ (_)_ __ (_) ____|   _| | ___ _ __  | |__  _   _  | | | | \ | | | | | ___ _ __
 | '_ ` _ \| | '_ \| |  _|| | | | |/ _ \ '__| | '_ \| | | | | |_| |  \| | | | |/ _ \ '__|
 | | | | | | | | | | | |__| |_| | |  __/ |    | |_) | |_| | |  _  | |\  | |_| |  __/ |
 |_| |_| |_|_|_| |_|_|_____\__,_|_|\___|_|    |_.__/ \__, | |_| |_|_| \_|\___/ \___|_|
                                                     |___/

[OrangePi KunPeng Pro / Ascend 310B real hardware boot OK!]
UART0=0xc4010000 (IRQ 201), GICD=0xd0000000, Timer=48000000 Hz
Type 'help' for commands (top, tick, hwinfo, bench, wdg, reboot).

miniEuler #
```

== 基础功能验收

先验证 `lab10` 核心功能在真机上与 QEMU 行为完全一致：
- 输入 `top`：查看当前调度的两个任务（`PID 1` 空闲任务优先级 `63`，`PID 0` Shell 任务优先级 `9`，栈 `4096`）。
- 间隔 1 秒连续输入两次 `tick`：差值应稳定在约 `1000`（真实 `48 MHz` 硬件晶振分频出的 1000 Hz Tick）。
- 输入 `help`：列出全部真机扩展指令。

== Bonus 1：`hwinfo` —— 硅片指纹与 EL3 安全固件对话

在 QEMU 里运行的是纯软件虚拟出的 Cortex-A53（`MIDR_EL1 = 0x410FD034`），也没有真正的芯片级 BL31 安全监控固件。在真机 `miniEuler # ` 下输入 `hwinfo`（实现位于 `bsp/board_bonus.c`）：

```text
miniEuler # hwinfo
```

它会直接从硬件寄存器和 EL3 固件读取以下只有真机才具备的信息：
+ *真实硅片标识 `MIDR_EL1`*：读取到 `0x001FD022`（TaishanV200M，支持 SVE 向量扩展），而非 QEMU 模拟的 `0x410FD034`。
+ *物理时钟与中断控制器规格*：真实 `48,000,000 Hz` 晶振与 `SoC` 上电毫秒数，以及 `GICD_TYPER` 报告的真实 `320` 路硬件中断。
+ *直连 EL3 ARM Trusted Firmware BL31*：通过一条 `smc #0`（Secure Monitor Call）指令跨特权级调用真实固件的 `PSCI_VERSION`（`0x84000000`）与 `PSCI_AFFINITY_INFO`（`0xC4000004`），当场打印固件版本（`PSCI v1.1`）以及芯片上 4 颗物理核心的实时电源状态（`CPU0=ON`, `CPU1=OFF`, `CPU2=OFF`, `CPU3=OFF`）。

== Bonus 2：`bench` —— 真机 vs QEMU 真实硬件测速

输入 `bench`，内核会基于物理硬件计数器 `CNTPCT_EL0` 连续执行三项无缓存/裸机基准测试：
+ *ALU 整型混合计算*：500 万轮 64 位乘加与异或移位（输出耗时与 `Mops/s`）；
+ *RAM 顺序读写带宽*：64 KiB 缓冲区循环 64 轮共 8 MiB 读写（输出耗时与 `MiB/s`）；
+ *100 次 OS Tick 真实时钟误差*：使用 `wfi` 等待 100 次定时器中断，对照物理 `CNTPCT_EL0` 检验是否精确落在 `100000 us` 附近。

真机运行完整三项约需 *3.5 秒*（ALU 约 3 s、RAM 约 0.4 s、100 Ticks 约 0.1 s）。有趣的是：因为 `lab10` 默认关闭了 MMU 与 I/D-Cache（`SCTLR_EL1 = 0`），真机此时每条指令和每次读写都直接穿透到 LPDDR，所以 ALU/RAM 速度反而远慢于*不模拟 Cache 缺失惩罚*的 QEMU；但第 `[3]` 项基于物理晶振的 100 次 Tick 精度却远比 QEMU 稳定——这是观察“硬件 Cache 价值与真实时钟精度”的绝佳反差实验。

== Bonus 3：`wdg` 与 `wdg bite` —— 真实硬件看门狗救活“死机”系统

QEMU `virt` 机型并未实现这块开发板上的 SBSA Generic Watchdog（控制基址 `0xC42E0000`，喂狗基址 `0xC42F0000`）。

+ 输入 `wdg`：查看看门狗控制寄存器 `WCS`、超时偏移 `WOR` 与比较值 `WCV` 当前状态（启动时 `main.c` 已将其关闭，所以你能稳定运行超过 20 秒）。
+ 输入 `wdg bite`：内核会主动停止喂狗，将硬件看门狗设为 *1.5 秒/阶段* 并进入死循环模拟“操作系统彻底卡死”。你会亲眼在串口看到：
  - `t ≈ 1500 ms` 时硬件自动拉高第一阶段超时标志 `WS0=1`；
  - `t ≈ 3000 ms` 时触发第二阶段 `WS1`，*芯片硬件强行冷复位整个 SoC*，重新从 `hboot1` 引导并自动拉起 `miniEuler`！

这正是嵌入式与服务器操作系统在内核死锁后“自救重启”的底层硬件机制。

== Bonus 4：`reboot` 与进阶 DIY 挑战（板载物理绿灯 `GPIO4_19`）

- *软控硬重启*：输入 `reboot`，`miniEuler` 会通过 `smc #0` 向 EL3 BL31 发送 `PSCI_SYSTEM_RESET`（`0x84000009`），触发板级硬件重启。
- *进阶 DIY 挑战（零外设硬件点灯）*：查阅官方手册 §3.4 可知，开发板 MIPI LCD 与 CAMERA0 接口之间焊有一颗*软件可控的物理绿色 LED*，连接至 `GPIO4_19`（无需任何 40-pin 杜邦线！）。欢迎有兴趣的同学在恢复 openEuler 后，先用板载 `/opt/opi_test/devmem/devmem` 探查 `GPIO4`（基址 `0xA0160000`）与其 pinctrl（`0xA0140000`）在点亮/熄灭时的寄存器值，再把它写进 `miniEuler` 的新内核任务中，实现“用自己写的抢占调度器控制板载物理绿灯闪烁”。

= 还原 TF 卡为原装 openEuler <restore-chapter>

因为我们烧录时只覆盖了 `MB 16`（主内核槽，约 171 KiB），原装 openEuler 内核仍然*一字节未损地保存在同一张 TF 卡的 `MB 144` 备槽（sector `294912`）中*，后面的 ext4 系统分区也完全未动。下面给出两种还原方案。

== 场景 A：有 TF 读卡器（最简单，3 秒恢复，【宿主机】）

+ 直接拔掉 Type-C 电源给开发板断电（`miniEuler` 无文件系统，直接断电完全安全），拔出已刷入 `miniEuler` 的 TF 卡（下称*卡 1*），插入电脑 TF 读卡器。
+ 在*【宿主机 · 窗口 2】*运行 `lsblk` 确认读卡器盘符（例如 `/dev/sdX` 或 `/dev/mmcblk0`，*注意是整盘设备名，不要带分区号 `1` 或 `p1`*）。
+ 在*【宿主机 · 窗口 2】*将卡内 `MB 144` 备槽的 30 MiB 原装内核直接拷回 `MB 16` 主槽：
  ```bash
  # 【宿主机 · 窗口 2】
  sudo dd if=/dev/sda bs=512 skip=294912 count=61440 of=/dev/sda seek=32768 conv=fsync status=progress
  sync
  ```
+ 弹出 TF 卡，插回开发板通电，即可直接回到原来的 openEuler（原有文件全部保留）。

== 场景 B：没有读卡器，但有一张正常的备份 TF 卡（纯内存热插拔恢复，【开发板串口】）

当手头没有 TF 读卡器、但有另一张完好的 openEuler TF 卡（下称*卡 2*）时，可以利用开发板自身把*卡 1* 救回来。

#warning-block[
  *为什么不能开机后直接拔出卡 2？*
  正常开机后，openEuler 的根文件系统 `/` 挂载在卡 2 的 `/dev/mmcblk1p1` 上。若直接拔卡，后续执行的 `dd`、动态库 `libc.so.6` 一旦触发缺页读盘就会报错甚至卡死，还可能损坏卡 2 的 ext4 日志。
  *正确做法*：先把恢复所需的极简命令和动态库全部拷贝到内存盘 `tmpfs`，验证独立可运行后把卡 2 根分区设为只读（零写盘、保护卡 2），切入纯内存 `chroot` 环境，再物理换卡写回 `MB 16`。
]

请严格按以下 6 步操作（全程在*【开发板串口 · 窗口 1（`screen` 内）】*执行）：

=== 1. 用备份卡（卡 2）正常启动开发板并登录 `root`

给运行 `miniEuler` 的板子拔掉 Type-C 电源，弹出*卡 1*、插入*卡 2*，保持窗口 1 的 `screen -S kp /dev/ttyACM0 115200` 打开并重新上电；待进入 openEuler 后，用 `root`（密码 `openEuler`）登录。

=== 2. 在内存（`tmpfs`）中构建完全脱离 TF 卡的微型恢复环境

复制以下整段命令到*【开发板串口 · 窗口 1】*执行（把 `sh`/`dd`/`ls`/`cat`/`sleep`/`sync`/`dmesg`/`tail` 及其依赖的 `.so` 动态链接库全部加载到 RAM）：

```bash
# 【开发板串口 · 窗口 1】
mkdir -p /run/rescue
mount -t tmpfs -o size=64M tmpfs /run/rescue
for cmd in /bin/sh /bin/dd /bin/ls /bin/cat /bin/sleep /bin/sync /bin/dmesg /bin/tail; do
  [ -e "$cmd" ] && cp -L --parents "$cmd" /run/rescue/
  ldd "$cmd" 2>/dev/null | awk '$3 ~ /^\// {print $3} $1 ~ /^\// {print $1}' | while read -r lib; do
    [ -e "$lib" ] && cp -L --parents "$lib" /run/rescue/
  done
done
mkdir -p /run/rescue/{dev,sys,proc}
mount --bind /dev /run/rescue/dev
mount --bind /sys /run/rescue/sys
mount --bind /proc /run/rescue/proc
```

=== 3. 拔卡前先自检内存环境（关键安全步骤！）

*在触碰 TF 卡之前*，先测试纯内存环境能否独立运行 `dd`：

```bash
# 【开发板串口 · 窗口 1】
chroot /run/rescue /bin/dd --version
```

只有看到正确打印 `dd (coreutils) ...` 时才继续下一步！如果报错（例如缺少动态库），直接重新核对上一步，此时完全没有触动任何硬件。

=== 4. 保护卡 2 为只读，并切入纯内存 Shell

执行下面四条命令，将卡 2 缓冲落盘并置为只读（确保拔出卡 2 绝不会损坏其文件系统），随后用 `exec chroot` 让当前终端彻底脱离卡 2：

```bash
# 【开发板串口 · 窗口 1】
sync
echo 1 > /proc/sys/kernel/sysrq
echo u > /proc/sysrq-trigger
PATH=/bin:/usr/bin exec chroot /run/rescue /bin/sh
```

看到上方打印了 `sysrq: Emergency Remount R/O` 且串口提示符变为 `sh-5.1#`（或 `#`）后，你的 Shell 已 100% 运行在 RAM 中。

=== 5. 物理热插拔换卡并重扫 TF 卡控制器 <hotswap-rescan>

实测该板子的 `82010000.sdhci1` 控制器不会因热插拔自动重新枚举新卡（换卡后 `/dev/mmcblk1` 仍保留开机时卡 2 的旧设备号 `179, 0`），因此*换卡后必须通过 `sysfs` 解绑再重新绑定控制器*：

+ *保持开发板不断电*，轻轻按下弹出*卡 2* 并收好；
+ 将待恢复的*卡 1*（刷了 `miniEuler` 的那张）插入同一个 TF 卡槽；
+ 在内存 Shell 中执行解绑与重绑，强制内核重新初始化卡 1：
  ```sh
  # 【开发板内存 Shell · 窗口 1】
  for f in /sys/bus/platform/drivers/*/82010000.sdhci1; do DRV="${f%/82010000.sdhci1}"; done
  echo 82010000.sdhci1 > "$DRV/unbind"
  sleep 1
  echo 82010000.sdhci1 > "$DRV/bind"
  sleep 2
  ls -l /dev/mmcblk*
  ```
+ *核对新卡已重新枚举*：观察 `ls -l /dev/mmcblk*` 的次设备号与时间戳——若从开机时的 `179, 0`（`00:00`）变为新的 `179, 8`（时间戳更新为当前运行时间），即确认内核已切到刚插入的*卡 1*。

#note-block[
  解绑控制器后，后台日志轮转进程（如 `log_file_rotate`）若访问已拔出的卡 2 旧只读挂载点，`dmesg` 可能刷出若干 `EXT4-fs error (device mmcblk1p1)` 报错。这属于预期现象，卡 2 拔出前已只读同步，不会对卡 1 或卡 2 造成任何损坏，可放心忽略。
]

=== 6. 从卡 1 自身备槽恢复原装内核并重启

确认上一步次设备号已更新（通常仍为 `/dev/mmcblk1`，若变为 `/dev/mmcblk2` 则对应替换）后，将卡 1 自身的备槽（`MB 144 = 294912`）拷回主槽（`MB 16 = 32768`）：

```sh
# 【开发板内存 Shell · 窗口 1】
dd if=/dev/mmcblk1 bs=512 skip=294912 count=61440 of=/dev/mmcblk1 seek=32768 conv=fsync
sync
```

等待 `dd` 输出 `61440+0 records out`（约 31 MB，耗时 1–3 秒）且 `sync` 返回提示符后，直接通过内核触发硬件重启（或直接拔插 Type-C 电源线；此时卡 1 未挂载任何文件系统、`dd` 已 `conv=fsync` 落盘，直接断电或内核热重启均完全安全）：

```sh
# 【开发板内存 Shell · 窗口 1】
echo b > /proc/sysrq-trigger
```

#note-block[
  *三种状态下的安全断电规则*：
  + 正常运行 openEuler 时：必须先执行 `poweroff` 关机，再拔电源或拔 TF 卡；
  + 运行 `miniEuler` 裸机内核时：无 TF 卡驱动与文件系统，可直接拔插 Type-C 断电（或输入 `reboot`）；
  + 上述纯内存热插拔恢复完成后：卡 2 已在只读态安全拔出，卡 1 未挂载文件系统且裸扇区已 `fsync`，直接 `echo b > /proc/sysrq-trigger` 或拔插电源均安全。
]

上电后约 15 秒，串口将完整启动回到原装 openEuler 登录界面，卡 1 与卡 2 均完好无损。

= 常见故障速查

#figure(
  three-line-table[
    | 现象 | 常见原因 | 排查与解决 |
    | ---- | -------- | ---------- |
    | 串口彻底无任何输出 | Micro USB 仅充电线无数据芯，或串口设备号变了 | 换数据线，在【宿主机】检查 `ls /dev/ttyACM*` 与拨码开关（须断电生效） |
    | `dd: 打开 '/dev/mmcblk1' 失败: 没有那个文件或目录` | 把【开发板串口】内的方式 A 命令误敲在了【宿主机】上，或板内 TF 卡编号不是 `mmcblk1` | 读卡器烧录请改用【宿主机】方式 B 并先 `lsblk` 查盘符（`/dev/sdX` 或 `/dev/mmcblk0`）；板内烧录请确认位于窗口 1 的 `screen` 并用 `lsblk` 核对设备名 |
    | 串口传镜像时报 `No screen session found` 或 `Device or resource busy` | 打开串口时未带 `-S kp`，或试图直接重定向 `> /dev/ttyACM0` | 用 `screen -S kp /dev/ttyACM0 115200` 打开串口，再用 `screen -S kp -X stuff` 逐行发送，不要直接写 `/dev/ttyACM0` |
    | 串口传镜像后 `sha256sum` 不一致或停在 `>` | 串口发送过快导致硬件 RX FIFO 丢字节，或忘记发送结尾 `EOF` | 窗口 1 按 `Ctrl-C` 中断，把方式 A 第 3 步的 `sleep 0.02` 调大到 `0.04` 重传；或改用网线 `scp` / U 盘拷贝 |
    | UEFI 打印 `load image fail` 或自动回退到原系统 | `uimage` 头部校验失败或未用 `pack_310b_image.py` 打包 | 确认 `hexdump` 开头 64 B 含 `ARMd` 且用 `pack_310b_image.py` 打包，核对 `seek=32768` |
    | 打印出 `miniEuler` 横幅，但约 20 秒后板子自动重启 | 忘记关闭 SBSA 看门狗 `0xC42E0000` 或 Tick 未运行 | 检查 `main.c` 入口是否写了 `*(volatile U32 *)0xC42E0000 = 0` 且 `tick` 计数递增 |
    | 能看到 `miniEuler # ` 但敲键盘完全没反应 | 未配置 `GICD_IROUTER[201]=0`、未清 `ICC_CTLR_EL1`、或错用了 UART2 (`0x82230000`) | 核对 `cpu_config.h`（`UART_BASE_ADDR=0xC4010000`, `UART_INT_NUM=201`）与 `pl011.c`、`hwi_init.c` |
    | 进内存 `chroot` 后提示 `command not found` 或 `No such file` | 漏拷动态链接器 `/lib/ld-linux-aarch64.so.1`，或未设置 `PATH=/bin:/usr/bin` | 第五章场景 B 第 3 步先自检 `chroot /run/rescue /bin/dd --version`；进入后若缺 PATH 执行 `export PATH=/bin:/usr/bin` |
    | 热插拔换卡后 `dd` 报 I/O 错误或未生效 | 未执行 `82010000.sdhci1` 解绑重绑，仍指向卡 2 的旧 `179, 0` 句柄 | 严格按第五章场景 B 第 5 步 `unbind`/`bind`，确认 `ls -l /dev/mmcblk*` 次设备号变为 `179, 8` 后再写回 |
  ],
  caption: "真机上板与恢复常见故障速查表",
) <troubleshooting-table>
