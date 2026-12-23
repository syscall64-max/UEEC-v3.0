CC = gcc
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

COMMON_FLAGS = -fno-stack-protector \
               -fno-asynchronous-unwind-tables \
               -fno-unwind-tables \
               -fcf-protection=none

.PHONY: all hex disasm info analysis check clean

all: data.o data.pie.o \
     data.text.bin data.data.bin \
     data.pie.text.bin data.pie.data.bin

data.o: data.c
	$(CC) -O2 -fno-pie $(COMMON_FLAGS) -c $< -o $@

data.pie.o: data.c
	$(CC) -O2 -fPIE $(COMMON_FLAGS) -c $< -o $@

data.text.bin: data.o
	$(OBJCOPY) -O binary -j .text $< $@

data.data.bin: data.o
	$(OBJCOPY) -O binary -j .data $< $@

data.pie.text.bin: data.pie.o
	$(OBJCOPY) -O binary -j .text $< $@

data.pie.data.bin: data.pie.o
	$(OBJCOPY) -O binary -j .data $< $@

hex: all
	xxd -g 1 data.o
	xxd -g 1 data.pie.o
	xxd -g 1 data.text.bin
	xxd -g 1 data.pie.text.bin
	xxd -g 1 data.data.bin
	xxd -g 1 data.pie.data.bin

disasm: data.o data.pie.o
	$(OBJDUMP) -dr -Mintel data.o
	$(OBJDUMP) -dr -Mintel data.pie.o

info: data.o data.pie.o
	$(READELF) -h -SW -sW -rW data.o
	$(READELF) -h -SW -sW -rW data.pie.o
	$(READELF) -x .rela.text data.o
	$(READELF) -x .rela.text data.pie.o

analysis: hex disasm info

check: all
	sha256sum -c SHA256SUMS
	cmp data.data.bin data.pie.data.bin

clean:
	rm -f data.o data.pie.o \
	      data.text.bin data.data.bin \
	      data.pie.text.bin data.pie.data.bin
