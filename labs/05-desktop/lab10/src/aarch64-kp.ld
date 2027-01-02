/* demos/hi3093/build/hi3093.ld */
ENTRY(__text_start)

_stack_size = 0x10000;
_heap_size = 0x40000;

MEMORY
{
    IMU_SRAM (rwx) : ORIGIN = 0x40200000, LENGTH = 0x800000 /* 内存区域 */
    MMU_MEM (rwx) : ORIGIN = 0x40a00000, LENGTH = 0x800000 /* 内存区域 */
}

PHDRS { code PT_LOAD FLAGS(5); ro PT_LOAD FLAGS(4); rw PT_LOAD FLAGS(6); }

SECTIONS
{
    text_start = .;
    .start_bspinit :
    {
        __text_start = .; /* __text_start 指向当前位置， "." 表示当前位置 */
        KEEP(*(.text.bspinit))
    } > IMU_SRAM :code

    .start_text :
    {
        KEEP(*(.text.startup))
    } > IMU_SRAM

    .text :
    {
        *(.text)
        *(.text.*)
        *(*.text)
        . = ALIGN(8);
        __text_end = .;
    } > IMU_SRAM
    . = ALIGN(8);
    data_copy_start = .;

    .rodata ALIGN(4096) :
    {
        . = ALIGN(8);
        __rodata_start = .;
        *(.rodata)
        *(.rodata.*)
        . = ALIGN(8);
        __rodata_end = .;
    } > IMU_SRAM :ro

    .eh_frame :
    {
        . = ALIGN(8);
        __os_unwind_table_start = .;
        *(.eh_frame)
        __os_unwind_table_end = .;
    } > IMU_SRAM

    .percpu.data ALIGN(4096) :
    {
        __rw_start = .;
        __os_per_cpu_start = .;
        *(.os.percpu.data)
        __os_per_cpu_end = .;
        LONG (ALIGNOF(.percpu.data))
    } > IMU_SRAM :rw

    .data :
    {
        . = ALIGN(8);
        __data_start = .;
        *(.data)
        *(.data.*)
        *(.os.data .os.data.*)
        . = ALIGN(8);
        __os_text_start = .;
        QUAD(__text_start)
        QUAD(__text_end)
        __os_text_end = .;
        __data_end = .;
    } > IMU_SRAM :rw

    .llt.bss :
    {
        _llt_bss_start = .;
        *__code_measure_stub*.o(.bss)
        *__code_measure_stub*.o(.bss.*)
        _llt_bss_end = .;
    } > IMU_SRAM :rw

    .bss (NOLOAD) :
    {
        . = ALIGN(8);
        __bss_start__ = .;
        *(.bss)
        *(.bss.*)
        *(.os.bss .os.bss.*)
        *(COMMON)
        . = ALIGN(8);
        __bss_end__ = .;
    } > IMU_SRAM :rw

    .heap ALIGN(16) (NOLOAD) :
    {
        . = ALIGN(8);
        PROVIDE (__HEAP_INIT = .);
        . = . + _heap_size; /* 堆空间 */
        . = ALIGN(8);
        PROVIDE (__HEAP_END = .);
    } > IMU_SRAM :rw

    .stack ALIGN(16) (NOLOAD) :
    {
        . = ALIGN(8);
        PROVIDE (__os_sys_sp_start = .);
        . = . + _stack_size; /* 栈空间 */
        . = ALIGN(8);
        PROVIDE (__os_sys_sp_end = .);
    } > IMU_SRAM :rw
    end = .;

    ASSERT(__os_sys_sp_end <= 0x40400000, "kernel exceeds L3 mapping")
    .mmu.table.base :
    {
        PROVIDE (g_mmu_page_begin = .);
        PROVIDE (g_mmu_page_end = g_mmu_page_begin + 0x8000);
    } > MMU_MEM :NONE
}
