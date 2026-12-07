/* ARM11 worker image copied to BLIT11_CODE before AUDIO_CMD_RUN11. */
OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(blit11_entry)

SECTIONS
{
    . = 0x25100000;

    .text :
    {
        KEEP(*(.text.entry))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    }

    .data :
    {
        *(.data .data.*)
        . = ALIGN(4);
    }

    .bss :
    {
        *(.bss .bss.*)
        *(COMMON)
    }

    ASSERT(SIZEOF(.bss) == 0, "ARM11 worker must not require zero-initialized data")
    ASSERT(. <= 0x25180000, "ARM11 worker overlaps its parameter block")

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.ARM.attributes*)
        *(.comment*)
        *(.note*)
    }
}
