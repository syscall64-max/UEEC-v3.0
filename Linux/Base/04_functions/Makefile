CC = gcc
OBJCOPY = objcopy
OBJDUMP = objdump
READELF = readelf

COMMON_FLAGS = -O2 -fno-pie \
               -fno-stack-protector \
               -fno-asynchronous-unwind-tables \
               -fno-unwind-tables \
               -fcf-protection=none

.PHONY: all hex disasm info analysis check clean

all: functions.o functions.sections.o \
     functions.text.bin local_add.bin \
     global_double.bin experiment_entry.bin

functions.o: functions.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

functions.sections.o: functions.c
	$(CC) $(COMMON_FLAGS) -ffunction-sections -c $< -o $@

functions.text.bin: functions.o
	$(OBJCOPY) -O binary -j .text $< $@

local_add.bin: functions.sections.o
	$(OBJCOPY) -O binary -j .text.local_add $< $@

global_double.bin: functions.sections.o
	$(OBJCOPY) -O binary -j .text.global_double $< $@

experiment_entry.bin: functions.sections.o
	$(OBJCOPY) -O binary -j .text.experiment_entry $< $@

hex: all
	xxd -g 1 functions.o
	xxd -g 1 functions.sections.o
	xxd -g 1 functions.text.bin
	xxd -g 1 local_add.bin
	xxd -g 1 global_double.bin
	xxd -g 1 experiment_entry.bin

disasm: functions.o functions.sections.o
	$(OBJDUMP) -dr -Mintel functions.o
	$(OBJDUMP) -dr -Mintel functions.sections.o

info: functions.o functions.sections.o
	$(READELF) -h -SW -sW -rW functions.o
	$(READELF) -h -SW -sW -rW functions.sections.o
	$(READELF) -x .rela.text functions.o
	$(READELF) -x .rela.text.experiment_entry functions.sections.o
	size functions.o functions.sections.o

analysis: hex disasm info

check: all
	sha256sum -c SHA256SUMS
	cmp -n 5 functions.text.bin local_add.bin
	cmp -i 16:0 -n 5 functions.text.bin global_double.bin

clean:
	rm -f functions.o functions.sections.o \
	      functions.text.bin local_add.bin \
	      global_double.bin experiment_entry.bin
