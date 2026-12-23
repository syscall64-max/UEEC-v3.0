__attribute__((noipa))
static unsigned long local_add(unsigned long a,
                               unsigned long b)
{
    return a + b;
}

__attribute__((noipa))
unsigned long global_double(unsigned long value)
{
    return value * 2;
}

unsigned long experiment_entry(void)
{
    unsigned long value;

    value = local_add(10, 10);
    value = global_double(value);

    return value + 2;
}
