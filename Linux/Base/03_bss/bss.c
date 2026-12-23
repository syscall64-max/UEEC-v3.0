static char buffer[4096];

void _start(void)
{
    buffer[0] = 'B';

    long result = 1;

    __asm__ volatile (
        "syscall"
        : "+a"(result)
        : "D"(1L),
          "S"(buffer),
          "d"(2UL)
        : "rcx", "r11", "memory"
    );

    result = 60;

    __asm__ volatile (
        "syscall"
        : "+a"(result)
        : "D"(0L)
        : "rcx", "r11", "memory"
    );

    __builtin_unreachable();
}
