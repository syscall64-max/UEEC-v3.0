# UEEC v3.0 — contributor and AI instructions

This separate repository contains the experimental UEEC 3.0 generation. The legacy project is https://github.com/syscall64-max/UEEC and is not modified by work here.

- Communicate with the owner in Georgian; code and technical identifiers in English.
- Read PROJECT_STATUS.md, current branch and HEAD, relevant specifications and source before starting. Follow Core/Specification/DEVELOPMENT_PROCESS.md. Owner approval of stage-specific specification and acceptance plan is required before implementation.
- Use a separate work branch. Never change main directly, merge without explicit owner approval, force-push, delete branches, or alter historical evidence.
- Compilation, functional tests, emulation, simulation and benchmarking are restricted to owner-authorized local Ubuntu infrastructure. No GitHub-hosted or Codex cloud build/test or dependency installation. Do not enable or change GitHub Actions or create workflows. Static inspection is permitted.
- Report actual results with exact commit and environment; do not claim PASS without evidence. Imported historical results are not fresh validation.
- Treat untrusted binary inputs with appropriate validation and preserve safety checks; no arbitrary external executable fixtures during validation.
- Keep shared headers incremental, and synchronize approved specifications, implementation and tests. No speculative expansion, silent compatibility changes, or deletion of existing functionality.
- Preserve original research provenance. Never commit credentials or private keys. Check both accounts' active tasks before modifying shared branches.
