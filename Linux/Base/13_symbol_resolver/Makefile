CC = gcc

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

BASE_DIR = ../10_container_format
CONVERTER_DIR = ../11_elf_to_ueec
META_DIR = ../12_ueec_metadata

CPPFLAGS = \
    -I$(BASE_DIR) \
    -I$(CONVERTER_DIR) \
    -I$(META_DIR)

BASE_SRC = $(addprefix $(BASE_DIR)/, \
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

RESOLVER_SRC = \
    ueec_registry.c \
    ueec_export_lookup.c \
    ueec_import_resolve.c \
    ueec_dependency_graph.c \
    ueec_dependency_build.c \
    ueec_binding_plan.c

SOURCES = $(BASE_SRC) $(META_SRC) $(RESOLVER_SRC)

HEADERS = $(wildcard *.h) \
          $(wildcard $(BASE_DIR)/*.h) \
          $(wildcard $(CONVERTER_DIR)/*.h) \
          $(wildcard $(META_DIR)/*.h)

TESTS = \
    test_registry \
    test_export_lookup \
    test_import_resolve \
    test_dependency_graph \
    test_dependency_build \
    test_binding_plan \
    test_binding_graph

.PHONY: all check check-artifacts clean

all: ueec_resolve_info $(TESTS)

ueec_resolve_info: ueec_resolve_info.c $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $< -o $@

$(TESTS): %: %.c $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $< -o $@

check: all check-artifacts
	@set -e; \
	for test in $(TESTS); do \
	    echo "=== $$test ==="; \
	    ./$$test; \
	done
	@echo "=== Independent CLI regression ==="
	python3 check_resolver.py
	$(MAKE) check-artifacts
	@echo "Stage 13 complete regression: PASS"

check-artifacts:
	@set -e; \
	for manifest in ../*/SHA256SUMS; do \
	    echo "=== $$manifest ==="; \
	    (cd "$$(dirname "$$manifest")" && sha256sum -c SHA256SUMS); \
	done

clean:
	rm -f ueec_resolve_info $(TESTS) *.o
