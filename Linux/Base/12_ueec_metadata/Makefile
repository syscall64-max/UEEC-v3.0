CC = gcc

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

UEEC_DIR = ../10_container_format
CONVERTER_DIR = ../11_elf_to_ueec

CPPFLAGS = -I$(UEEC_DIR) -I$(CONVERTER_DIR)

BASE_SRC = $(addprefix $(UEEC_DIR)/, \
    ueec_wire.c \
    ueec_layout.c \
    ueec_mapping.c \
    ueec_storage.c \
    ueec_names.c \
    ueec_reader.c)

META_SRC = \
    ueec_meta_status.c \
    ueec_package_view.c \
    ueec_reloc_decode.c \
    ueec_export_decode.c \
    ueec_import_decode.c \
    ueec_validate_records.c \
    ueec_package_validate.c

HEADERS = $(wildcard *.h) \
          $(wildcard $(UEEC_DIR)/*.h) \
          $(wildcard $(CONVERTER_DIR)/*.h)

TESTS = \
    test_reloc_decode \
    test_export_decode \
    test_import_decode \
    test_package_view \
    test_validate_records \
    test_package_validate

.PHONY: all check check-artifacts clean

all: ueec_metadata_info $(TESTS)

ueec_metadata_info: ueec_metadata_info.c $(BASE_SRC) $(META_SRC) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BASE_SRC) $(META_SRC) $< -o $@

test_reloc_decode: test_reloc_decode.c ueec_reloc_decode.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_reloc_decode.c $< -o $@

test_export_decode: test_export_decode.c ueec_export_decode.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_export_decode.c $< -o $@

test_import_decode: test_import_decode.c ueec_import_decode.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_import_decode.c $< -o $@

test_package_view: test_package_view.c ueec_package_view.c $(BASE_SRC) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BASE_SRC) ueec_package_view.c $< -o $@

test_validate_records: test_validate_records.c ueec_validate_records.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) ueec_validate_records.c $< -o $@

test_package_validate: test_package_validate.c $(BASE_SRC) $(META_SRC) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(BASE_SRC) $(META_SRC) $< -o $@

check: all check-artifacts
	@echo "=== RELOCATION decoder ==="
	./test_reloc_decode
	@echo "=== EXPORT decoder ==="
	./test_export_decode
	@echo "=== IMPORT decoder ==="
	./test_import_decode
	@echo "=== Package View ==="
	./test_package_view
	@echo "=== Reference validation ==="
	./test_validate_records
	@echo "=== Integrated package validation ==="
	./test_package_validate
	@echo "=== Metadata regression ==="
	python3 check_metadata.py
	@echo "=== Final artifact verification ==="
	$(MAKE) check-artifacts
	@echo "Stage 12 complete regression: PASS"

check-artifacts:
	@set -e; \
	for manifest in ../*/SHA256SUMS; do \
	    echo "=== $$manifest ==="; \
	    (cd "$$(dirname "$$manifest")" && sha256sum -c SHA256SUMS); \
	done

clean:
	rm -f ueec_metadata_info $(TESTS)
