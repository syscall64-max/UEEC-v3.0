extern int add(int a, int b);
extern int multiply(int a, int b);

static const char message[] = "Hello\n";

struct {
    const char *message;
    int (*add)(int, int);
    int (*multiply)(int, int);
} mixed = {
    message + 2,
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
