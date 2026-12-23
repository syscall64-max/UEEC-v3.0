MAKEFLAGS += -rR
.SUFFIXES:
.DEFAULT_GOAL := all

PYTHON = python3
SOURCES = add.c abi_probe.c storage_probe.c reloc_probe.c syscall_probe.c

.PHONY: all check verify-reference verify-inputs rebuild analysis

all: rebuild

verify-reference:
	sha256sum -c SHA256SUMS
	$(PYTHON) check_artifacts.py

verify-inputs:
	set -e; for dir in ../01_write ../02_data ../03_bss ../04_functions ../05_relocations ../06_multiple_objects; do (cd "$$dir" && sha256sum -c SHA256SUMS); done

rebuild:
	set -eu; tmp=$$(mktemp -d /tmp/ueec-stage07-build.XXXXXX); trap 'rm -rf -- "$$tmp"' EXIT; cp -- $(SOURCES) build_artifacts.sh check_artifacts.py SHA256SUMS "$$tmp/"; cd "$$tmp"; sh build_artifacts.sh; sha256sum -c SHA256SUMS; $(PYTHON) check_artifacts.py

check: verify-inputs verify-reference rebuild
	@echo "Stage 07 validation completed."

analysis: verify-reference
	set -e; for file in *.o; do echo "=== $$file ==="; readelf -h -SW -sW -rW "$$file"; done
