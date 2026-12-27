MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

CC = gcc
PYTHON = python3

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

IDENT = elf_ident.c
HEADER = $(IDENT) elf_header.c
SECTION = $(HEADER) elf_section.c
STRING = $(SECTION) elf_string.c
PAYLOAD = $(SECTION) elf_payload.c
SYMBOL = $(STRING) elf_payload.c elf_symbol.c
RELOCATION = $(SYMBOL) elf_relocation.c

HEADERS = elf_ident.h elf_header.h elf_bytes.h elf_section.h elf_string.h elf_payload.h elf_symbol.h elf_relocation.h

TOOLS = elf_info elf_header_info elf_section_info elf_string_info elf_payload_info elf_symbol_info elf_relocation_info elf_inspect

TESTS = test_elf_ident test_elf_header test_elf_section test_elf_string test_elf_payload test_elf_symbol test_elf_relocation

PROGRAMS = $(TOOLS) $(TESTS)

CHECK_SCRIPTS = check_ident.py check_header.py check_section.py check_string.py check_payload.py check_symbol.py check_relocation.py check_integrated.py check_malformed.py

PREVIOUS_STAGES = ../01_write ../02_data ../03_bss ../04_functions ../05_relocations ../06_multiple_objects ../07_multi_architecture

.PHONY: all check unit-check reference-check verify-inputs clean

all: $(PROGRAMS)

$(PROGRAMS): $(HEADERS)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

elf_info: $(IDENT) main.c
test_elf_ident: $(IDENT) test_elf_ident.c

elf_header_info: $(HEADER) header_info.c
test_elf_header: $(HEADER) test_elf_header.c

elf_section_info: $(SECTION) section_info.c
test_elf_section: $(SECTION) test_elf_section.c

elf_string_info: $(STRING) string_info.c
test_elf_string: $(STRING) test_elf_string.c

elf_payload_info: $(PAYLOAD) payload_info.c
test_elf_payload: $(PAYLOAD) test_elf_payload.c

elf_symbol_info: $(SYMBOL) symbol_info.c
test_elf_symbol: $(SYMBOL) test_elf_symbol.c

elf_relocation_info: $(RELOCATION) relocation_info.c
test_elf_relocation: $(RELOCATION) test_elf_relocation.c

elf_inspect: $(RELOCATION) elf_inspect.c

verify-inputs:
	set -e; for dir in $(PREVIOUS_STAGES); do (cd "$$dir" && sha256sum -c SHA256SUMS); done

unit-check: $(TESTS)
	set -e; for program in $(TESTS); do echo "=== $$program ==="; ./$$program; done

reference-check: $(TOOLS) verify-inputs
	set -e; for script in $(CHECK_SCRIPTS); do echo "=== $$script ==="; $(PYTHON) "$$script"; done

check: unit-check reference-check
	@echo "Stage 08 ELF parser validation: PASS"

clean:
	rm -f $(PROGRAMS)
