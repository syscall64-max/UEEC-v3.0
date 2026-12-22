CC = gcc
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

COMMON_FLAGS = -fno-stack-protector \
               -fno-asynchronous-unwind-tables \
               -fno-unwind-tables \
               -fcf-protection=none

.PHONY: all hex disasm info analysis check clean

all: write.o write.pie.o \
     write.text.bin write.rodata.bin \
     write.pie.text.bin write.pie.rodata.bin

write.o: write.c
	$(CC) -O2 -fno-pie $(COMMON_FLAGS) -c $< -o $@

write.pie.o: write.c
	$(CC) -O2 -fPIE $(COMMON_FLAGS) -c $< -o $@

write.text.bin: write.o
	$(OBJCOPY) -O binary -j .text $< $@

write.rodata.bin: write.o
	$(OBJCOPY) -O binary -j .rodata $< $@

write.pie.text.bin: write.pie.o
	$(OBJCOPY) -O binary -j .text $< $@

write.pie.rodata.bin: write.pie.o
	$(OBJCOPY) -O binary -j .rodata $< $@

hex: all
	xxd -g 1 write.o
	xxd -g 1 write.pie.o
	xxd -g 1 write.text.bin
	xxd -g 1 write.pie.text.bin
	xxd -g 1 write.rodata.bin
	xxd -g 1 write.pie.rodata.bin

disasm: write.o write.pie.o
	$(OBJDUMP) -dr -Mintel write.o
	$(OBJDUMP) -dr -Mintel write.pie.o

info: write.o write.pie.o
	$(READELF) -h -SW -sW -rW write.o
	$(READELF) -h -SW -sW -rW write.pie.o
	$(READELF) -x .rela.text write.o
	$(READELF) -x .rela.text write.pie.o

analysis: hex disasm info

check: all
	sha256sum -c SHA256SUMS
	cmp write.rodata.bin write.pie.rodata.bin

clean:
	rm -f write.o write.pie.o \
	      write.text.bin write.rodata.bin \
	      write.pie.text.bin write.pie.rodata.bin
