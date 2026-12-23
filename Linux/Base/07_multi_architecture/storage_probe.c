struct storage_layout {
    unsigned char tag;
    unsigned int word32;
    unsigned long word;
    void *pointer;
    unsigned long long word64;
};

struct storage_layout initialized = {
    .tag = 0xA5,
    .word32 = 0x11223344U,
    .word = 0x55667788UL,
    .pointer = 0,
    .word64 = 0x1122334455667788ULL
};

unsigned char bss_buffer[4096];

const unsigned char rodata_message[] = "UEEC";

__attribute__((used, section(".probe.layout")))
const unsigned char layout_info[] = {
    sizeof(struct storage_layout),
    _Alignof(struct storage_layout),
    __builtin_offsetof(struct storage_layout, tag),
    __builtin_offsetof(struct storage_layout, word32),
    __builtin_offsetof(struct storage_layout, word),
    __builtin_offsetof(struct storage_layout, pointer),
    __builtin_offsetof(struct storage_layout, word64)
};
