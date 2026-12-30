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
    ueec_reader.c \
    ueec_writer.c)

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

LINKER_SRC = \
    ueec_link_input.c \
    ueec_link_mapping.c \
    ueec_link_names.c \
    ueec_link_container.c \
    ueec_link_binding.c

SOURCES = $(BASE_SRC) \
          $(META_SRC) \
          $(RESOLVER_SRC) \
          $(LINKER_SRC)

HEADERS = $(wildcard *.h) \
          $(wildcard $(UEEC_DIR)/*.h) \
          $(wildcard $(CONVERTER_DIR)/*.h) \
          $(wildcard $(META_DIR)/*.h) \
          $(wildcard $(RESOLVER_DIR)/*.h)

TESTS = \
    test_link_input \
    test_link_mapping \
    test_link_names \
    test_link_container \
    test_link_binding

.DEFAULT_GOAL := all

.PHONY: all check check-artifacts reference-tools clean

all: ueec_link $(TESTS) reference-tools

ueec_link: ueec_link.c $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $< -o $@

$(TESTS): %: %.c $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $< -o $@

reference-tools:
	$(MAKE) -C $(CONVERTER_DIR) elf_to_ueec
	$(MAKE) -C $(META_DIR) ueec_metadata_info

check: all check-artifacts
	@set -e; \
	for test in $(TESTS); do \
	    echo "=== $$test ==="; \
	    ./$$test; \
	done
	@echo "=== Compiler pipeline ==="
	python3 check_compiler_pipeline.py
	@echo "=== Independent CLI regression ==="
	python3 check_linker.py
	@echo "=== Final artifact verification ==="
	$(MAKE) check-artifacts
	@echo "Stage 15 complete regression: PASS"

check-artifacts:
	@set -e; \
	for manifest in ../*/SHA256SUMS; do \
	    echo "=== $$manifest ==="; \
	    (cd "$$(dirname "$$manifest")" && sha256sum -c SHA256SUMS); \
	done

clean:
	rm -f ueec_link $(TESTS) $(LINKER_SRC:.c=.o)
