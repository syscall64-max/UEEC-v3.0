MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

CC = gcc
PYTHON = python3

PARSER_DIR = ../08_elf_parser
BUILD_DIR = .build

CPPFLAGS = -I$(PARSER_DIR)
CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

ALLOC_FLAGS = -fno-builtin-malloc -fno-builtin-calloc -fno-builtin-realloc -fno-builtin-free

WRAP_FLAGS = -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free

IR_SOURCES = ir_target.c ir_source.c ir_payload.c ir_section.c ir_symbol.c ir_relocation.c ir_module.c ir_validate.c ir_elf_validate.c ir_elf_import.c

PARSER_SOURCES = elf_ident.c elf_header.c elf_section.c elf_string.c elf_payload.c elf_symbol.c elf_relocation.c

IR_HEADERS = $(wildcard *.h)
PARSER_HEADERS = $(wildcard $(PARSER_DIR)/*.h)

IR_OBJECTS = $(addprefix $(BUILD_DIR)/,$(IR_SOURCES:.c=.o))
PARSER_OBJECTS = $(addprefix $(BUILD_DIR)/,$(PARSER_SOURCES:.c=.o))

COMMON_OBJECTS = $(IR_OBJECTS) $(PARSER_OBJECTS)

TESTS = test_ir_target test_ir_module test_ir_payload test_ir_section test_ir_module_sections test_ir_symbol test_ir_module_symbols test_ir_relocation test_ir_module_relocations test_ir_lifecycle test_ir_resource_limits test_ir_validate_sections test_ir_validate_graph test_ir_validate_elf_sections test_ir_validate_elf_symbols test_ir_validate_elf_relocations test_ir_import_sections test_ir_import_symbols test_ir_import_relocations test_ir_import_lifecycle test_ir_import_malformed

WRAPPED_TESTS = test_ir_lifecycle test_ir_import_lifecycle test_ir_import_malformed

TOOLS = ir_info

PROGRAMS = $(TESTS) $(TOOLS)

PREVIOUS_STAGES = ../01_write ../02_data ../03_bss ../04_functions ../05_relocations ../06_multiple_objects ../07_multi_architecture

.PHONY: all check verify-inputs sanitizer clean

all: $(PROGRAMS)

$(BUILD_DIR):
	mkdir -p $@

$(IR_OBJECTS): $(BUILD_DIR)/%.o: %.c $(IR_HEADERS) $(PARSER_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ALLOC_FLAGS) -c $< -o $@

$(PARSER_OBJECTS): $(BUILD_DIR)/%.o: $(PARSER_DIR)/%.c $(PARSER_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ALLOC_FLAGS) -c $< -o $@

$(WRAPPED_TESTS): EXTRA_LDFLAGS = $(WRAP_FLAGS)

$(PROGRAMS): %: %.c $(COMMON_OBJECTS) $(IR_HEADERS) $(PARSER_HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(ALLOC_FLAGS) $< $(COMMON_OBJECTS) $(EXTRA_LDFLAGS) -o $@

verify-inputs:
	set -e; for dir in $(PREVIOUS_STAGES); do (cd "$$dir" && sha256sum -c SHA256SUMS); done

check: all verify-inputs
	set -e; for test in $(TESTS); do echo "=== $$test ==="; ./$$test; done
	set -e; set -- ../01_write/*.o ../02_data/*.o ../03_bss/*.o ../04_functions/*.o ../06_multiple_objects/*.o ../07_multi_architecture/*.o; test "$$#" -eq 49; ./test_ir_import_relocations --corpus "$$@"
	set -e; set -- ../05_relocations/*.elf ../06_multiple_objects/*.elf; test "$$#" -eq 9; ./test_ir_import_relocations --reject-exec "$$@"
	$(PYTHON) check_ir_corpus.py
	@echo "Stage 09 complete regression: PASS"

sanitizer: verify-inputs
	bash check_sanitizers.sh

clean:
	rm -f -- $(PROGRAMS) $(COMMON_OBJECTS)
	@if [ -d "$(BUILD_DIR)" ]; then rmdir -- "$(BUILD_DIR)"; fi
