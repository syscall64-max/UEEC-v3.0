extern int add(int a, int b);
extern int multiply(int a, int b);

int (*math_ptrs[])(int, int) = {
    add,
    multiply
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
