# UEEC v3.0 — project status and migration

Snapshot: 2026-12-20. Imported from legacy UEEC branch [research/ueec-3.0-exit](https://github.com/syscall64-max/UEEC/tree/research/ueec-3.0-exit), commit [a94c867959bc627624814ec1da4ffb459cd839ce](https://github.com/syscall64-max/UEEC/commit/a94c867959bc627624814ec1da4ffb459cd839ce), subtree Git tree 476fd7008f31e15890bf217370cf83199e8b1c8b. Historical source and evidence remain in the original repository.

Imported the 50 tracked files of UEEC_3.0 into this standalone repository root without content changes, plus LICENSE from the legacy repository. The original source paths inside the subtree remain intact (Core/, Linux/). The original README is preserved. No older UEEC generations or workflows imported. This import does not resolve the design gates or establish a new tested baseline. No compilation, runtime test or benchmark executed during migration.

Current working scope: see [design decisions](Core/Specification/DESIGN_DECISIONS_20261215.md), [development process](Core/Specification/DEVELOPMENT_PROCESS.md), [previous wire draft](Core/Specification/FORMAT.md), and [first experiment](Linux/CPU/01_Shellcodes/01_Exit/README.md). The newer design discussion supersedes conflicting older draft assumptions; first-stage specification and acceptance plan still require approval. Historical full execution experiment remains NOT RUN, and previous structural tests only establish their recorded scope.

## Historical UEEC 3.0 status entries

The following entries are copied from the source branch PROJECT_STATUS.md, with only relative specification links adapted to the standalone root. Old commit identifiers refer to the source repository.

## 2026-12-14 — UEEC 3.0 design bootstrap

Separate development branch only. Versioned directories added with historical tree references; original paths retained for compatibility pending migration review. No active .github workflows on this branch; do not open a PR or merge while legacy hosted CI policy remains unresolved. UEEC 3.0 header and draft EXIT experiment design added. No build, tests, runner dispatch or benchmark. Load address semantics and wire version are open design gates.

## 2026-12-14 — Single-package scope and metadata primitives

Experiment 01 now requires exactly one package per file. 144 planned file configurations; 432 execution configurations. Experiment 02 (selection and multi-package) deferred. Added explicit endian integer read/write helpers, control-byte encoding, metadata unit test source, and a case-directory inventory generator. No compilation or tests executed. No CI enabled. Address and granulation semantics remain open.

## 2026-12-14 — Metadata record writer

Added bounded explicit serializers for file/package/layout/mapping/section headers and byte-level metadata test source. No complete file generator yet; load mode and granulation remain unresolved. No compilation or tests run.

## 2026-12-14 — Metadata readers and checked size arithmetic

Added bounded record readers for file, package, layout and section metadata, plus checked addition, multiplication and rounding primitives. Added round-trip and rejection test source. These are structural primitives, not a full file parser or granulation policy. No compilation or execution performed. No CI changes.

## 2026-12-14 — Record-level EXIT validation

Added mapping decoder and single-package metadata relationship checks with rejection test source. Scope is record-level only; full file layout, name tables, granulation and load semantics remain open. Not compiled or tested. No CI or runner dispatch.

## 2026-12-14 — Owner-local validation and HEADER sizing

Owner reported 4/4 strict GCC metadata suites twice and 4/4 ASan/UBSan suites with leak detection enabled at c2c1141, x86-64 Ubuntu GCC 15.2.0. Added evidence summary, agreed compact/granulated/mixed loading design, and checked logical runtime HEADER size helper with test source. New source NOT RUN; full generator and validator remain pending. No active CI added.

## 2026-12-14 — Runtime HEADER arithmetic plan

Owner reported PASS for test_header_size at 94ae85e. Added pure checked arithmetic for runtime metadata/table offsets and region rounding, with 384 loop cases and boundary assertions. Caller-provided alignment and granule are experimental parameters, not a ratified wire policy. New suite NOT RUN. No compilation or execution performed by assistant.

## 2026-12-14 — Section extent invariants

Owner reported PASS for test_header_plan at cfc0545 (14 suite executions total, six distinct suites). Documented approved reserved bits, section/data size semantics and default/explicit placement policy. Added non-executing checked file extent validator and boundary test source. New suite NOT RUN. Complete file parser, generator and loader remain pending. No CI changes.

## 2026-12-14 — Structural integration

Owner reported PASS for test_file_spans at d8f21c3 (15 suite executions, seven distinct suites). Added bounded non-executing integration of metadata readers, record validation and extent validation for one named package and two sections. Fixture assumptions: one nonempty name at index zero; HEADER starts at file offset zero, data_size equals metadata length; exact file extent, no trailing bytes; encode zero as in prior record validator. These are narrow test-profile assumptions, not newly ratified general wire rules. Test source covers 144 inert configurations, all truncations, trailing bytes, reserved bits and name errors, and compiles packed structure assertions. NOT RUN. No CI changes.

## 2026-12-14 — Local Makefile interface

Owner reported PASS for test_structure at c469a5e (16 suite executions, eight distinct suites). Added local make all, test, sanitize, x86-64, clean and help targets. Unique temporary build directories cleaned on exit; other architecture targets fail explicitly pending implementation. No new tests run; Makefile awaits owner validation. No hosted CI.

## 2026-12-14 — Synthetic file I/O integration

Owner reported make all: eight strict and eight ASan/UBSan suites PASS at 4ba8963; make clean completed. Cumulative 32 suite executions. Added fixed inert metadata fixture file round-trip test: 144 profiles, exact byte comparison, padding checks, structural validation and automatic temporary file cleanup. This is not a general executable generator or loader. New test NOT RUN; existing Makefile discovers it automatically. No hosted CI.

## 2026-12-14 — Abstract strategy policy

Owner reported make all PASS (nine strict and nine sanitizer suites) at f168299; make clean completed. Cumulative 50 suite executions. Added pure policy decision model and 75 assertions across simulated availability, explicit/automatic choices and invalid inputs. No actual resource allocation or loader implementation. New test NOT RUN; Makefile discovers it automatically. No hosted CI.

## 2026-12-14 — Aggregate size accounting

Owner reported make all PASS (ten strict and ten sanitizer suites) at cd8d35c; make clean completed. Cumulative 70 suite executions. Added inert-record aggregate size accounting with six granules, 1..64 record counts and overflow/rejection assertions. This is a size statistics model only, not an actual image placement or loader. New suite NOT RUN. Existing Makefile discovers it automatically. No hosted CI.

## 2026-12-14 — Cross-component regression

Owner reported make all PASS (eleven strict and eleven sanitizer suites) at b5a08d1; make clean completed. Cumulative 92 suite executions. Added one integrated regression suite covering 144 fixed inert metadata profiles, decoded size accounting, independent HEADER arithmetic for 4/8-byte widths, and simulated strategy selection including rejection of truncated input. No actual memory placement or execution. New suite NOT RUN. Existing Makefile discovers it automatically. No hosted CI.

## 2026-12-15 — Static audit corrections

Owner reported 12 strict and 12 sanitizer suites PASS at 4fb76ea; cumulative 116 executions. Clarified independent file/package endian semantics, corrected record-level reserved load_type validation, added four endian combinations and reserved-value tests. New matrix inventories use x86-64; existing case records are retained and their status reused. Existing x86_64 inventories are not migrated automatically. Tests NOT RUN; owner-local testing only. No wire layout changes.

## 2026-12-15 — Redesign discussion documented

See [UEEC 3.0 design decisions](Core/Specification/DESIGN_DECISIONS_20261215.md). Documents common structural width, independent endianness, optional final always-compact LOADINFO, relocation/import metadata roles, separate EXPORT/RESOURCE, shared names and deferred multi-package ISA/distribution work. Open wire decisions explicitly recorded. Docs only; no tests run. Backup preserved at 4fb76ea. Static audit changes at 81c2ca6 await local tests.

## 2026-12-15 — Specification-first research process

Owner requires discussion and approved stage-specific documentation before implementation, specification-derived tests, synchronized revisions of documentation/source/tests, owner-local validation, and closure before advancing. See [development process](Core/Specification/DEVELOPMENT_PROCESS.md). Added corresponding AGENTS.md instruction. Documentation only; no implementation changes or tests run. First-stage wire specification still requires final decisions and owner approval.

## 2026-12-15 — Further design decisions

Updated [design decisions](Core/Specification/DESIGN_DECISIONS_20261215.md): retain Package Header format and unchanged File Header in Experiment 01; exactly one CODE section per package; eliminate the separate Package Layout table; mandatory package names with shared name indices (superseding optional-name proposal). LOADINFO runtime-table handling remains undecided. Documentation only; no implementation or test changes; no tests run.

## 2026-12-15 — Runtime design and incremental development decisions

Updated design discussion and development process: separate runtime section count/address width; LOADINFO excluded from runtime table; optional name-storage reuse with full preservation mode; environment-derived granulation without new wire fields; section-type final permissions; incremental shared headers and identifiers. Exact runtime layout, name-policy default/interface, current type IDs and revised wire acceptance plan remain open. Documentation only; no source changes, compilation or tests. Design discussion continues pending owner approval.
