MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

CC = gcc
PYTHON = python3

CFLAGS = -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror

LIB_SOURCES = ueec_wire.c ueec_layout.c ueec_storage.c ueec_mapping.c ueec_names.c ueec_writer.c ueec_reader.c

LIB_OBJECTS = $(LIB_SOURCES:.c=.o)

HEADERS = ueec.h ueec_wire.h ueec_layout.h ueec_storage.h ueec_mapping.h ueec_names.h ueec_writer.h ueec_reader.h

TESTS = test_ueec_layout test_ueec_wire test_ueec_package test_ueec_sections test_ueec_container_layout test_ueec_storage test_ueec_mapping test_ueec_names test_ueec_writer_plan test_ueec_writer test_ueec_reader_metadata test_ueec_reader test_ueec_roundtrip

TOOLS = ueec_info

PROGRAMS = $(TESTS) $(TOOLS)

CHECK_SCRIPTS = check_ueec_fixtures.py check_ueec_malformed.py

PREVIOUS_STAGES = ../01_write ../02_data ../03_bss ../04_functions ../05_relocations ../06_multiple_objects ../07_multi_architecture

.PHONY: all check regression verify-inputs verify-reference sanitize clean

all: $(PROGRAMS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

$(PROGRAMS): %: %.c $(LIB_OBJECTS) $(HEADERS)
	$(CC) $(CFLAGS) $< $(LIB_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

verify-inputs:
	set -e; for dir in $(PREVIOUS_STAGES); do (cd "$$dir" && sha256sum -c SHA256SUMS); done

verify-reference:
	sha256sum -c SHA256SUMS

regression: all
	set -eu; tmp=$$(mktemp -d /tmp/ueec-stage10-regression.XXXXXX); trap 'rm -rf -- "$$tmp"' EXIT; cp -- $(PROGRAMS) $(CHECK_SCRIPTS) SHA256SUMS "$$tmp/"; cd "$$tmp"; for program in $(TESTS); do echo "=== $$program ==="; ./$$program; done; echo "=== Rebuilt artifacts ==="; sha256sum -c SHA256SUMS; for script in $(CHECK_SCRIPTS); do echo "=== $$script ==="; $(PYTHON) "$$script"; done

check: verify-inputs verify-reference regression
	@echo "Stage 10 complete regression: PASS"

sanitize:
	CC="$(CC)" sh check_sanitizers.sh

clean:
	rm -f $(PROGRAMS) $(LIB_OBJECTS)
