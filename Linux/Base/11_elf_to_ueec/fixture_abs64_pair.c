static const char message[] = "Hello\n";

const char *message_ptrs[] = {
    message,
    message + 2
};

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
