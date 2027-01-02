# S11 独立复测批次 20270101T073540Z

本目录记录 S11 在 WSL2 下的独立复测。manifest.json 记录环境、工具链和 100 个源码文件的 SHA-256，与代码提交 a17b2ef 的 S11 工程核对一致。各组的 build.json 记录编译选项及 ELF 校验值，80 份按实验组和轮次命名的 .uart 文件对应同名 .status 文件。

从本仓库根目录运行复算脚本。

```sh
python3 -B report/evidence/s11/recompute.py report/evidence/s11
```

八组的汇总及逐轮统计应与 results.json 一致。regression.txt 与 shell-test.txt 为单独归档的 S11 回归与 Shell 专测。
