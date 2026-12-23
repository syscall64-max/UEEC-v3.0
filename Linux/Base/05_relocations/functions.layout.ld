ENTRY(experiment_entry)

SECTIONS
{
    .text.local_add 0x401000 :
    {
        *(.text.local_add)
    }

    .text.global_double 0x402000 :
    {
        *(.text.global_double)
    }

    .text.experiment_entry 0x403000 :
    {
        *(.text.experiment_entry)
    }

    /DISCARD/ :
    {
        *(.comment)
        *(.note.GNU-stack)
    }
}
