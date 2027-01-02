# 03 版独立复核记录

独立重建使用 WSL2 Ubuntu 22.04.5、AArch64 GCC 11.4.0、QEMU 6.2.0 和 GDB 12.1。准确版本和源码提交见 environment.txt。复现命令从本仓库根目录执行。

```sh
work_dir=$(mktemp -d)
cp -a labs/03-qemu-labs "$work_dir/baseline"
cd "$work_dir/baseline"
python3 -u tools/check.py
bash tools/debug.sh
```

run-1.txt 保留检查命令的终端输出，results.txt 列出 12 项 PASS。debug.txt 为四项调试命令的完整输出，lab1-gdb.txt、lab4-gdb.txt、lab8-gdb.txt 和 lab10-gdb.txt 分别保存四个实际断点。
