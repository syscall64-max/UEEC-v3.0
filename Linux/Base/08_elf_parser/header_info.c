#include "elf_header.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <elf-file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    FILE *file = fopen(argv[1], "rb");

    if (!file) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }

    uint8_t data[64];

    size_t size = fread(
        data, 1, sizeof(data), file
    );

    if (ferror(file)) {
        fprintf(stderr, "File read error\n");
        fclose(file);
        return EXIT_FAILURE;
    }

    if (fclose(file) != 0) {
        perror("fclose");
        return EXIT_FAILURE;
    }

    ueec_elf_header header;

    ueec_elf_status status =
        ueec_elf_parse_header(
            data, size, &header
        );

    if (status != UEEC_ELF_OK) {
        fprintf(
            stderr,
            "ELF error: %s\n",
            ueec_elf_status_string(status)
        );

        return EXIT_FAILURE;
    }

    printf("File: %s\n", argv[1]);

    printf("Class: %u\n",
        (unsigned)header.ident.elf_class);

    printf("Encoding: %u\n",
        (unsigned)header.ident.encoding);

    printf("Type: %u\n",
        (unsigned)header.type);

    printf("Machine: %u\n",
        (unsigned)header.machine);

    printf("Version: %" PRIu32 "\n",
        header.version);

    printf("Entry: 0x%" PRIx64 "\n",
        header.entry);

    printf("Program header offset: %" PRIu64 "\n",
        header.phoff);

    printf("Section header offset: %" PRIu64 "\n",
        header.shoff);

    printf("Flags: 0x%" PRIx32 "\n",
        header.flags);

    printf("ELF header size: %u\n",
        (unsigned)header.ehsize);

    printf("Program header entry size: %u\n",
        (unsigned)header.phentsize);

    printf("Program header count: %u\n",
        (unsigned)header.phnum);

    printf("Section header entry size: %u\n",
        (unsigned)header.shentsize);

    printf("Section header count: %u\n",
        (unsigned)header.shnum);

    printf("Section name table index: %u\n",
        (unsigned)header.shstrndx);

    printf("Header validation: PASS\n");

    return EXIT_SUCCESS;
}
