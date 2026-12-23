extern unsigned int external_add(
    unsigned int a,
    unsigned int b
);

extern unsigned int external_value;

unsigned int call_add(
    unsigned int a,
    unsigned int b
)
{
    return external_add(a, b) + 1U;
}

unsigned int read_value(void)
{
    return external_value;
}

unsigned int *external_pointer = &external_value;
