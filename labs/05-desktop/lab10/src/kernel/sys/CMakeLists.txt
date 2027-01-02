set(SRCS prt_sys.c heap.c string.c ramfs.c)
add_library(sys OBJECT ${SRCS})  # OBJECT类型只编译生成.o目标文件，但不实际链接成库
