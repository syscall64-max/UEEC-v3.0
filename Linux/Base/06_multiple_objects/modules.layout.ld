ENTRY(experiment_entry)

SECTIONS
{
    .text.add 0x401000 :
    {
        add.o(.text)
    }

    .text.main 0x402000 :
    {
        main.o(.text)
    }

    .text.multiply 0x403000 :
    {
        multiply.o(.text)
    }

    /DISCARD/ :
    {
        *(.comment)
        *(.note.GNU-stack)
    }
}
