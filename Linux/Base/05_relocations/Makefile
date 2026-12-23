MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

CC = gcc
LD = ld
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror

DEMOS = relocate_demo relocate_multi relocate_functions

CASES = write.absolute write.relative data.absolute data.relative bss.absolute bss.relative

ELFS = $(addsuffix .elf,$(CASES)) functions.monolithic.elf functions.modular.elf

REFERENCE_BINS = $(addsuffix .text.bin,$(CASES)) functions.monolithic.text.bin functions.modular.entry.bin

INPUT_OBJECTS = ../01_write/write.o ../01_write/write.pie.o ../02_data/data.o ../02_data/data.pie.o ../03_bss/bss.o ../03_bss/bss.pie.o ../04_functions/functions.o ../04_functions/functions.sections.o

.PHONY: all references relocate check analysis clean verify-inputs

all: references relocate test_reloc32

verify-inputs:
	@set -e; for dir in ../01_write ../02_data ../03_bss ../04_functions; do (cd "$$dir" && sha256sum -c SHA256SUMS); done

$(INPUT_OBJECTS):
	@test -f "$@"

references: $(ELFS) $(REFERENCE_BINS)

$(ELFS) relocate: | verify-inputs

write.absolute.elf: ../01_write/write.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.rodata=0x402000 $< -o $@

write.relative.elf: ../01_write/write.pie.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.rodata=0x402000 $< -o $@

data.absolute.elf: ../02_data/data.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.data=0x402000 $< -o $@

data.relative.elf: ../02_data/data.pie.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.data=0x402000 $< -o $@

bss.absolute.elf: ../03_bss/bss.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.bss=0x402000 $< -o $@

bss.relative.elf: ../03_bss/bss.pie.o
	$(LD) -m elf_x86_64 -e _start --section-start=.text=0x401000 --section-start=.bss=0x402000 $< -o $@

functions.monolithic.elf: ../04_functions/functions.o
	$(LD) -m elf_x86_64 -e experiment_entry --section-start=.text=0x401000 $< -o $@

functions.modular.elf: ../04_functions/functions.sections.o functions.layout.ld
	$(LD) -m elf_x86_64 -T functions.layout.ld $< -o $@

%.text.bin: %.elf
	$(OBJCOPY) -O binary -j .text $< $@

functions.modular.entry.bin: functions.modular.elf
	$(OBJCOPY) -O binary -j .text.experiment_entry $< $@

relocate_demo: reloc32.c reloc32.h demo.c
	$(CC) $(CFLAGS) reloc32.c demo.c -o $@

relocate_multi: reloc32.c reloc32.h demo_multi.c
	$(CC) $(CFLAGS) reloc32.c demo_multi.c -o $@

relocate_functions: reloc32.c reloc32.h demo_functions.c
	$(CC) $(CFLAGS) reloc32.c demo_functions.c -o $@

test_reloc32: reloc32.c reloc32.h test_reloc32.c
	$(CC) $(CFLAGS) reloc32.c test_reloc32.c -o $@

relocate: $(DEMOS)
	./relocate_demo
	./relocate_multi
	./relocate_functions

check: all
	./test_reloc32
	sha256sum -c SHA256SUMS
	set -e; for name in $(CASES); do cmp "$$name.text.bin" "$$name.ueec.bin"; echo "$$name: PASS"; done
	cmp functions.monolithic.text.bin functions.monolithic.ueec.bin
	cmp functions.modular.entry.bin functions.modular.ueec.bin
	@echo "All 8 regression comparisons: PASS"

analysis: references
	set -e; for file in $(ELFS); do $(READELF) -h -SW -sW -rW "$$file"; $(OBJDUMP) -d -Mintel "$$file"; done

clean:
	rm -f $(DEMOS) test_reloc32
