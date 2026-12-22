CC = gcc
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

CFLAGS = -O2 \
         -fno-pie \
         -fno-stack-protector \
         -fno-asynchronous-unwind-tables \
         -fno-unwind-tables \
         -fcf-protection=none

.PHONY: all hex disasm info analysis clean

all: exit.o exit.bin

exit.o: exit.c
	$(CC) $(CFLAGS) -c $< -o $@

exit.bin: exit.o
	$(OBJCOPY) -O binary -j .text $< $@

hex: all
	xxd -g 1 exit.o
	xxd -g 1 exit.bin

disasm: exit.o
	$(OBJDUMP) -d -Mintel exit.o

info: exit.o
	$(READELF) -h exit.o
	$(READELF) -SW exit.o
	$(READELF) -sW exit.o
	$(READELF) -rW exit.o

analysis: hex disasm info

clean:
	rm -f exit.o exit.bin
