# UEEC v3.0 — Development Instructions

## Project Objectives

Develop a universal binary container format through incremental, reproducible research experiments.

Derive format requirements from actual object code, executable code, processor architectures and execution environments.

Do not finalize the format prematurely.

## Development Principles

- Start with minimal experiments and gradually introduce complexity.
- Preserve previous experiments and their verification evidence.
- Document architecture, ABI, endianness, alignment, symbols and relocations.
- Do not assume compatibility across different architectures or operating systems.
- Preserve the distinction between object files, executable files and raw machine code.
- Document all significant format decisions.
- Obtain explicit owner approval before significant architectural changes.

## Local-Only Development Policy

- Compilation and testing must take place exclusively on the owner's local computer.
- Cloud compilation, testing, emulation, simulation and benchmarking are prohibited.
- Do not install build or test dependencies in cloud environments.
- GitHub Actions must not execute automated builds or tests.
- Static source analysis and documentation checks are permitted.
- Provide reproducible local build and validation commands.
- Never fabricate verification results.
- Mark unexecuted tests as NOT RUN.

## Repository Management

- Target repository: syscall64-max/UEEC-v3.0
- Verify the repository, branch, HEAD and working tree before each task.
- Read PROJECT_STATUS.md before starting work.
- Use independent development branches.
- Do not modify main directly.
- Obtain owner approval before commits, pushes, pull requests and merges.
- Do not force-push, rewrite history or delete branches without approval.
- Do not modify the original UEEC repository.

## Research Evidence

- Preserve approved experimental source files, build instructions and binary reference artifacts.
- Record compiler versions, compilation flags, file sizes and SHA-256 checksums.
- Treat historical verification evidence as specific to its recorded environment.
- Distinguish static inspection from runtime validation.

## Multi-Account Collaboration

Both ChatGPT accounts must follow the same repository instructions.

Before transferring work between accounts, record the current task, branch, commit, modifications, verification results, pending decisions and next action.

GitHub and the project documentation are the shared sources of project context.

## Communication

Communicate with the owner in Georgian.

Use English for source code, identifiers, technical documentation and commit messages.
