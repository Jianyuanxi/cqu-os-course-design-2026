set(SRCS shmsg.c commands.c)
add_library(shell OBJECT ${SRCS})  # OBJECT类型只编译生成.o目标文件，但不实际链接成库
option(DESKTOP "Enable framed serial requests from the local desktop" OFF)
if(DESKTOP)
    target_sources(shell PRIVATE desktop.c)
    target_compile_definitions(shell PRIVATE DESKTOP)
endif()
