CC = gcc
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

COMMON_FLAGS = -fno-stack-protector \
               -fno-asynchronous-unwind-tables \
               -fno-unwind-tables \
               -fcf-protection=none

.PHONY: all hex disasm info analysis check clean

all: bss.o bss.pie.o bss.text.bin bss.pie.text.bin

bss.o: bss.c
	$(CC) -O2 -fno-pie $(COMMON_FLAGS) -c $< -o $@

bss.pie.o: bss.c
	$(CC) -O2 -fPIE $(COMMON_FLAGS) -c $< -o $@

bss.text.bin: bss.o
	$(OBJCOPY) -O binary -j .text $< $@

bss.pie.text.bin: bss.pie.o
	$(OBJCOPY) -O binary -j .text $< $@

hex: all
	xxd -g 1 bss.o
	xxd -g 1 bss.pie.o
	xxd -g 1 bss.text.bin
	xxd -g 1 bss.pie.text.bin

disasm: bss.o bss.pie.o
	$(OBJDUMP) -dr -Mintel bss.o
	$(OBJDUMP) -dr -Mintel bss.pie.o

info: bss.o bss.pie.o
	$(READELF) -h -SW -sW -rW bss.o
	$(READELF) -h -SW -sW -rW bss.pie.o
	$(READELF) -x .rela.text bss.o
	$(READELF) -x .rela.text bss.pie.o
	size bss.o bss.pie.o

analysis: hex disasm info

check: all
	sha256sum -c SHA256SUMS

clean:
	rm -f bss.o bss.pie.o \
	      bss.text.bin bss.pie.text.bin
