CC = gcc

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

UEEC_DIR = ../10_container_format
CONVERTER_DIR = ../11_elf_to_ueec
META_DIR = ../12_ueec_metadata
RESOLVER_DIR = ../13_symbol_resolver

CPPFLAGS = -I$(UEEC_DIR) \
           -I$(CONVERTER_DIR) \
           -I$(META_DIR) \
           -I$(RESOLVER_DIR)

BASE_SRC = $(addprefix $(UEEC_DIR)/, \
    ueec_wire.c \
    ueec_layout.c \
    ueec_mapping.c \
    ueec_storage.c \
    ueec_names.c \
    ueec_reader.c)

META_SRC = $(addprefix $(META_DIR)/, \
    ueec_meta_status.c \
    ueec_package_view.c \
    ueec_reloc_decode.c \
    ueec_export_decode.c \
    ueec_import_decode.c \
    ueec_validate_records.c \
    ueec_package_validate.c)

RESOLVER_SRC = $(addprefix $(RESOLVER_DIR)/, \
    ueec_registry.c \
    ueec_export_lookup.c \
    ueec_import_resolve.c \
    ueec_dependency_graph.c \
    ueec_dependency_build.c \
    ueec_binding_plan.c)

RELOCATION_SRC = \
    ueec_abs64.c \
    ueec_address_map.c \
    ueec_local_relocation.c \
    ueec_import_relocation.c \
    ueec_patch_plan.c \
    ueec_patch_apply.c \
    ueec_relocation_engine.c

SOURCES = $(BASE_SRC) \
          $(META_SRC) \
          $(RESOLVER_SRC) \
          $(RELOCATION_SRC)

HEADERS = $(wildcard *.h) \
          $(wildcard $(UEEC_DIR)/*.h) \
          $(wildcard $(CONVERTER_DIR)/*.h) \
          $(wildcard $(META_DIR)/*.h) \
          $(wildcard $(RESOLVER_DIR)/*.h)

TESTS = \
    test_abs64 \
    test_address_map \
    test_local_relocation \
    test_import_relocation \
    test_patch_plan \
    test_patch_apply \
    test_relocation_engine \
    test_relocation_graph

.DEFAULT_GOAL := all

.PHONY: all check check-artifacts clean

all: $(TESTS)

$(TESTS): %: %.c $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $< -o $@

check: all check-artifacts
	@set -e; \
	for test in $(TESTS); do \
	    echo "=== $$test ==="; \
	    ./$$test; \
	done
	@echo "=== Final artifact verification ==="
	$(MAKE) check-artifacts
	@echo "Stage 14 complete regression: PASS"

check-artifacts:
	@set -e; \
	for manifest in ../*/SHA256SUMS; do \
	    echo "=== $$manifest ==="; \
	    (cd "$$(dirname "$$manifest")" && sha256sum -c SHA256SUMS); \
	done

clean:
	rm -f $(TESTS) $(RELOCATION_SRC:.c=.o)
