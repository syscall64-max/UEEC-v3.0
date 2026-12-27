unsigned char storage[4096];

unsigned char *storage_ptrs[] = {
    storage,
    storage + 31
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
