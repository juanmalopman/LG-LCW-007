/* Addresses of the functions and variables in the chip's own ROM. Realtek's file, build.ps1 tells the linker where it is */
INCLUDE export-rom_v02.txt

/* The chip always starts in its ROM */
ENTRY(Reset_Handler)

/* Memory regions. Everything runs from RAM: the flash only keeps the firmware, and the boot loader copies it from there to the RAM at every start */
MEMORY
{
    BOOT_RAM (rwx) : ORIGIN = 0x10000BC8, LENGTH = 0x5438  /* 21 KB for Realtek's boot loader. FreeRTOS reuses most of it as heap once the firmware runs (heap_5.c) */
    RAM (rwx)      : ORIGIN = 0x10006000, LENGTH = 0x69000 /* 420 KB of SRAM for the firmware */
    RTT_RAM (rw)   : ORIGIN = 0x1006F000, LENGTH = 0xFFC   /* The last 4 KB of SRAM, for Segger RTT. Realtek's code uses the very last word, at 0x1006FFFC */
    TCM (rwx)      : ORIGIN = 0x1FFF0000, LENGTH = 48K     /* RAM next to the CPU. It's 64 KB, the last 16 KB stay free for the main stack, which starts at 0x1FFFFFFC */
}

/* Sections */
SECTIONS
{
    /* Realtek's boot loader for starting from RAM. The chip's ROM jumps to it */
    .bootloader :
    {
        __ram_start_table_start__ = .;          /* It begins with a table of start addresses. Realtek's start-up code writes one of them */
        KEEP(*(.loader.data))
    } > BOOT_RAM

    /* The boot loader looks for this at 0x10006000: the address of the first function to run, and the text "RTKWin" to know that it's valid */
    .start_table :
    {
        __image2_entry_func__ = .;
        KEEP(*(.image2.ram.data*))
        __image2_validate_code__ = .;
        KEEP(*(.image2.validate.rodata*))
    } > RAM

    .text : ALIGN (4)
    {
        *(.text*)                               /* Program code section */
        *(.infra.ram.start*)                    /* From here on, code of Realtek's libraries, with their own section names */
        *(.hal.flash.text*)
        *(.hal.sdrc.text*)
        *(.wlan.text*)
    } > RAM

    .rodata : ALIGN (4)
    {
        *(.rodata*)                             /* Read-only data section */
        *(.wlan.rodata*)
    } > RAM

    .data : ALIGN (4)
    {
        *(.data*)                               /* Initialized data section. The boot loader or the J-Link load it straight to its place, so nothing needs copying at startup */
        *(.wlan.data*)
        . = ALIGN(4);                           /* The boot loader copies the firmware out of the flash in words of 4 bytes, and with any other size it wouldn't stop at the end */
    } > RAM

    .bss (NOLOAD) : ALIGN (4)
    {
        __bss_start__ = .;   /* Realtek's start-up code fills everything up to __bss_end__ with zeros */
        *(.bss*)                                /* Uninitialized data */
        *(COMMON)
        *(.hal.flash.data*)
        *(.wlan.bss*)
        *(.wlan.bdsram.data*)
        *(.bfsram.data*)                        /* The heap of FreeRTOS */
        . = ALIGN(4);
        __bss_end__ = .;
    } > RAM

    end = .; /* First free address after the firmware */

    /* Section specifically for the Segger RTT Real Time Transfer control block. RTT Viewer needs its address: 0x1006F000.
       flash_writer.c, which doesn't use RTT, has its report for build.ps1 here instead */
    .rtt_cb (NOLOAD) :
    {
        KEEP(*(.rtt_control_block)) /* Keep this section even if seemingly unused */
    } > RTT_RAM

    /* Stacks for the tasks of the Wi-Fi library. Realtek's start-up code fills this with zeros too */
    .tcm_heap (NOLOAD) :
    {
        __tcm_bss_start__ = .;
        *(.tcm.heap)
        __tcm_bss_end__ = .;
    } > TCM

    /* The start-up code also clears the SDRAM, which isn't used here. Same start and end: nothing to clear */
    __sdram_bss_start__ = .;
    __sdram_bss_end__ = .;

    /* Tables for C++ exceptions */
    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}
