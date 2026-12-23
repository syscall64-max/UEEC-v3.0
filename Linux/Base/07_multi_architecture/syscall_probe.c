__attribute__((noreturn))
void _start(void)
{
#if defined(__x86_64__)

#if defined(__ILP32__)
    const unsigned long number = 0x4000003CUL;
#else
    const unsigned long number = 60UL;
#endif

    __asm__ volatile(
        "syscall"
        :
        : "a"(number), "D"(0UL)
        : "rcx", "r11", "memory", "cc"
    );

#elif defined(__i386__)

    __asm__ volatile(
        "int $0x80"
        :
        : "a"(1U), "b"(0U)
        : "memory", "cc"
    );

#elif defined(__aarch64__)

    register unsigned long number __asm__("x8") = 93;
    register unsigned long status __asm__("x0") = 0;

    __asm__ volatile(
        "svc #0"
        :
        : "r"(number), "r"(status)
        : "memory", "cc"
    );

#elif defined(__arm__)

    register unsigned long number __asm__("r7") = 1;
    register unsigned long status __asm__("r0") = 0;

    __asm__ volatile(
        "svc #0"
        :
        : "r"(number), "r"(status)
        : "memory", "cc"
    );

#elif defined(__riscv)

    register unsigned long number __asm__("a7") = 93;
    register unsigned long status __asm__("a0") = 0;

    __asm__ volatile(
        "ecall"
        :
        : "r"(number), "r"(status)
        : "memory"
    );

#else
#error Unsupported architecture
#endif

    __builtin_unreachable();
}
