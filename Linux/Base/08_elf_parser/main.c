#include "elf_ident.h"

#include <elf.h>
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

    uint8_t data[EI_NIDENT];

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

    ueec_elf_ident ident;

    ueec_elf_status status =
        ueec_elf_parse_ident(
            data,
            size,
            &ident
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

    printf("Magic: 7F 45 4C 46\n");

    printf(
        "Class: %s\n",
        ident.elf_class == ELFCLASS64
            ? "ELF64" : "ELF32"
    );

    printf(
        "Encoding: %s\n",
        ident.encoding == ELFDATA2LSB
            ? "Little Endian" : "Big Endian"
    );

    printf(
        "Version: %u\n",
        (unsigned)ident.version
    );

    printf(
        "OS/ABI: %u\n",
        (unsigned)ident.osabi
    );

    printf(
        "ABI Version: %u\n",
        (unsigned)ident.abi_version
    );

    printf("Identification validation: PASS\n");

    return EXIT_SUCCESS;
}
