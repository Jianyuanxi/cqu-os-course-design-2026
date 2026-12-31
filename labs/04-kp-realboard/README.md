# 第 2 组 · KunPeng Pro 上板交接

适用课程指定的 OrangePi KunPeng Pro / Ascend 310B。当前完成交叉编译和离线校验，尚未验证硬件。上板前请助教确认板型、介质、原系统备份和恢复方案，按[真机上板指南](guide.typ)操作。不要使用 QEMU 产物或未封装的 bin。

## 构建和校验

在 Linux 或 WSL 中进入本目录，使用干净的 out 目录。依赖 CMake、Make、AArch64 GNU 交叉工具链和 Python 3。

```sh
cmake -S lab10/src -B out
cmake --build out -j4
python3 tools/pack_310b_image.py --template tools/ascend310b_uimage_hdr.bin --input out/miniEuler.bin --output out/miniEuler_310b.img
python3 tools/verify_image.py out
```

本次 GCC 13.3.0 构建记录：

- ELF 入口 0x29000000，ARM64 Image 标识及三处 SHA-256 校验通过。链接器提示存在 RWX 段。
- 原始文件 166572 字节，封装后 175360 字节，最后 256 字节不可截掉。传输后核对完整文件的长度和 SHA-256。换工具链重建时使用本次重建的校验值。
- 本次 miniEuler_310b.img 的 SHA-256 为 `b20ef0c7b9e919a3b4cc2e3a20d7e53d067ffd6be666f47d9b411934794ffa3b`。

## 视频负责人现场记录

1. 留存板型、镜像摘要、启动横幅和完整串口日志。输入 `help`，确认有 `tstat` 及原板级命令。
2. 执行 `hwinfo`、`top`，间隔约一秒执行两次 `tick`，确认计数递增。
3. 间隔数秒执行两次 `tstat`。记录 CVAL、CNTFRQ、实际 Hz、偏差、missed、events、dropped。核对 cycles 和 ticks 递增，missed 不小于 events。统计从定时器初始化起算，跳过的周期不补入逻辑 Tick。
4. 输入 `tstatx` 应提示未知命令，再输入 `top` 检查恢复。运行 `bench`、`wdg` 记录板级状态。常规验收不触发看门狗复位。
5. 如启动异常或计数不变，保存现象，停止后续操作并请助教协助。结束后按约定恢复并确认原系统可启动。
