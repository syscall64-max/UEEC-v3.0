extern unsigned long stats_counter;

extern int stats_value(int value);

unsigned long *stats_counter_ptr =
    &stats_counter;

int (*stats_value_ptr)(int) =
    stats_value;

void _start(void)
{
    __asm__ volatile (
        "syscall"
        :
        : "a"(60L), "D"(0L)
        : "rcx", "r11", "memory"
    );

    __builtin_unreachable();
}
