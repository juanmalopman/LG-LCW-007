/* Memory regions */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 512K /* 512 KB Flash */
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 192K /* 192 KB SRAM */
}

/* Define the end of stack sectuib pointer "_estack" at the top of RAM */
endOfStackPointer = ORIGIN(RAM) + LENGTH(RAM);

/* Sections */
SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))     /* Vector table section, without the KEEP directive the garbage collector throws the vector table away */
        *(.text*)             /* Program code section */
        *(.rodata*)           /* Read-only data section */
    } > FLASH

     /* NEW section specifically for Segger RTT Real Time Transfer buffer */
    .rtt_cb (NOLOAD) : 
    {
        . = ALIGN(4);
        KEEP(*(.rtt_control_block)) /* Keep this section even if seemingly unused */
        . = ALIGN(4);
    } > RAM

    .data : ALIGN (4) /* Make it aligned to a 4-byte boundary for the processor to do all it's accessing at startup with 32 bit memory addressing */
    {
        startOfInitializedVariablesPointer = .;     /* Define the start of .data section pointer */
        *(.data*)                                   /* Initialized data section, contains variables with defined values at startup which will need copying from Flash at initialization */
        . = ALIGN(4);                               /* Add padding after .data for it to be 4-byte aligned */
        endOfInitializedVariablesPointer = .;       /* Define the end of .data section pointer */
    } > RAM AT > FLASH

    sourceInFlashOfInitializedVariablesValuesPointer = LOADADDR(.data);  /* Define the start of .data section values stored momentarily in Flash pointer */

    .bss : ALIGN (4) /* Make it aligned to a 4-byte boundary for the processor to do all it's accessing at startup with 32 bit memory addressing */
    {
        startOfUninitializedVariablesPointer = .;   /* Define the start of .bss section pointer */
        *(.bss*)                                    /* Uninitialized data */
        . = ALIGN(4);                               /* Add padding after .bss for it to be 4-byte aligned */
        endOfUninitializedVariablesPointer = .;     /* Define the end of .bss section pointer */
    } > RAM
}