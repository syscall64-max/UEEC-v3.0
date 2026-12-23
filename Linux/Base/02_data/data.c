static char message[] = "Hello\n";

void _start(void)
{
    message[0] = 'J';

    long result = 1;

    __asm__ volatile (
        "syscall"
        : "+a"(result)
        : "D"(1L),
          "S"(message),
          "d"(sizeof(message) - 1UL)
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
