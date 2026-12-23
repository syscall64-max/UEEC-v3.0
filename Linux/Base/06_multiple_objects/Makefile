MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

CC = gcc
LD = ld
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

OBJECT_FLAGS = -O2 -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fcf-protection=none

CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror

RELOC_DIR = ../05_relocations

OBJECTS = main.o add.o multiply.o
RAW_BINS = main.text.bin add.text.bin multiply.text.bin
REFERENCE_BINS = main.reference.bin add.reference.bin multiply.reference.bin

.PHONY: all check analysis clean verify-inputs

all: $(OBJECTS) $(RAW_BINS) modules.reference.elf $(REFERENCE_BINS) main.ueec.bin test_symbol_resolver test_reloc32_regression

verify-inputs:
	cd $(RELOC_DIR) && sha256sum -c SHA256SUMS

main.o: main.c functions.h
	$(CC) $(OBJECT_FLAGS) -c main.c -o $@

add.o: add.c functions.h
	$(CC) $(OBJECT_FLAGS) -c add.c -o $@

multiply.o: multiply.c functions.h
	$(CC) $(OBJECT_FLAGS) -c multiply.c -o $@

main.text.bin: main.o
	$(OBJCOPY) -O binary -j .text $< $@

add.text.bin: add.o
	$(OBJCOPY) -O binary -j .text $< $@

multiply.text.bin: multiply.o
	$(OBJCOPY) -O binary -j .text $< $@

modules.reference.elf: $(OBJECTS) modules.layout.ld
	$(LD) -m elf_x86_64 -T modules.layout.ld $(OBJECTS) -o $@

main.reference.bin: modules.reference.elf
	$(OBJCOPY) -O binary -j .text.main $< $@

add.reference.bin: modules.reference.elf
	$(OBJCOPY) -O binary -j .text.add $< $@

multiply.reference.bin: modules.reference.elf
	$(OBJCOPY) -O binary -j .text.multiply $< $@

link_demo: demo_link.c symbol_resolver.c symbol_resolver.h $(RELOC_DIR)/reloc32.c $(RELOC_DIR)/reloc32.h | verify-inputs
	$(CC) $(CFLAGS) -I$(RELOC_DIR) $(RELOC_DIR)/reloc32.c symbol_resolver.c demo_link.c -o $@

main.ueec.bin: main.text.bin link_demo
	./link_demo

test_symbol_resolver: symbol_resolver.c symbol_resolver.h test_symbol_resolver.c
	$(CC) $(CFLAGS) symbol_resolver.c test_symbol_resolver.c -o $@

test_reloc32_regression: $(RELOC_DIR)/reloc32.c $(RELOC_DIR)/reloc32.h $(RELOC_DIR)/test_reloc32.c | verify-inputs
	$(CC) $(CFLAGS) -I$(RELOC_DIR) $(RELOC_DIR)/reloc32.c $(RELOC_DIR)/test_reloc32.c -o $@

check: all
	./test_symbol_resolver
	./test_reloc32_regression
	LD="$(LD)" sh check_link_failures.sh
	sha256sum -c SHA256SUMS
	cmp main.reference.bin main.ueec.bin
	cmp add.text.bin add.reference.bin
	cmp multiply.text.bin multiply.reference.bin
	@echo "All 3 binary comparisons: PASS"

analysis: all
	set -e; for file in $(OBJECTS) modules.reference.elf; do $(READELF) -h -SW -sW -rW "$$file"; $(OBJDUMP) -dr -Mintel "$$file"; done

clean:
	rm -f link_demo test_symbol_resolver test_reloc32_regression
