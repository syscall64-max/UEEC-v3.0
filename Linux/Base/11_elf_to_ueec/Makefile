CC = gcc

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

ELF_DIR = ../08_elf_parser
IR_DIR = ../09_ir
UEEC_DIR = ../10_container_format

CPPFLAGS = -I$(ELF_DIR) -I$(IR_DIR) -I$(UEEC_DIR)

ELF_SRC = $(addprefix $(ELF_DIR)/, \
    elf_ident.c \
    elf_header.c \
    elf_section.c \
    elf_string.c \
    elf_payload.c \
    elf_symbol.c \
    elf_relocation.c)

IR_SRC = $(addprefix $(IR_DIR)/, \
    ir_target.c \
    ir_source.c \
    ir_payload.c \
    ir_section.c \
    ir_symbol.c \
    ir_relocation.c \
    ir_module.c \
    ir_validate.c \
    ir_elf_validate.c \
    ir_elf_import.c)

UEEC_SRC = $(addprefix $(UEEC_DIR)/, \
    ueec_wire.c \
    ueec_layout.c \
    ueec_mapping.c \
    ueec_storage.c \
    ueec_names.c \
    ueec_writer.c \
    ueec_reader.c)

LOCAL_SRC = elf_to_ueec.c ueec_elf_plan.c ueec_reloc_flat16.c ueec_export_flat16.c ueec_import16.c

SOURCES = $(LOCAL_SRC) $(ELF_SRC) $(IR_SRC) $(UEEC_SRC)

HEADERS = $(wildcard *.h) $(wildcard $(ELF_DIR)/*.h) \
          $(wildcard $(IR_DIR)/*.h) \
          $(wildcard $(UEEC_DIR)/*.h)

elf_to_ueec: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) -o $@

TESTS = test_legacy_layout \
        test_reloc_flat16 \
        test_export_flat16 \
        test_import16

test_legacy_layout: test_legacy_layout.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

test_reloc_flat16: test_reloc_flat16.c ueec_reloc_flat16.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_reloc_flat16.c $< -o $@

test_export_flat16: test_export_flat16.c ueec_export_flat16.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_export_flat16.c $< -o $@

test_import16: test_import16.c ueec_import16.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_import16.c $< -o $@

.PHONY: all check check-artifacts clean

all: elf_to_ueec $(TESTS)

check: all check-artifacts
	@echo "=== Legacy structure layouts ==="
	./test_legacy_layout
	@echo "=== RELOCATION encoder ==="
	./test_reloc_flat16
	@echo "=== EXPORT encoder ==="
	./test_export_flat16
	@echo "=== IMPORT encoder ==="
	./test_import16
	@echo "=== Base converter regression ==="
	python3 check_converter.py
	@echo "=== ABS64 regression ==="
	python3 check_abs64.py
	@echo "=== Package regression ==="
	python3 check_packages.py
	@echo "=== Mixed regression ==="
	python3 check_mixed.py
	@echo "=== Final artifact verification ==="
	$(MAKE) check-artifacts
	@echo "Stage 11 complete regression: PASS"

check-artifacts:
	@set -e; \
	for manifest in ../*/SHA256SUMS; do \
	    if [ "$$manifest" = "../11_elf_to_ueec/SHA256SUMS" ]; then continue; fi; \
	    echo "=== $$manifest ==="; \
	    (cd "$$(dirname "$$manifest")" && sha256sum -c SHA256SUMS); \
	done
	@echo "=== Stage 11 reference artifacts ==="
	sha256sum -c SHA256SUMS

clean:
	rm -f elf_to_ueec $(TESTS) ueec_elf_plan.o
