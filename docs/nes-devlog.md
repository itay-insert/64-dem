# NES emulator development log

## December 8, 2026

Started the 6502 CPU core under `shell/nes/`. Six commits went in, from `32e249cf` through `031f2ec4`.

- Added CPU reset code that reads the vector at `$FFFC`, along with register helpers for loads, stores, transfers, stack push and pull, and X/Y increment and decrement.
- Drafted the ALU routines for add and subtract with carry, bitwise operations, shifts and rotates, increment and decrement, comparisons, and `BIT`.
- Added status flag instructions, conditional branches, unconditional jumps, and stack routines for `JSR`, `RTS`, `RTI`, and `BRK`.
- Added opcode pattern tables with instruction lengths and cycle counts. Tightened `dispatch_pattern()` to match exact opcodes in the first two groups by checking each base opcode plus its valid offsets.
- Added `docs/6502-opcodes.txt` to `.gitignore` to keep the local opcode reference out of Git.

At the end of the session, `cpu.cpp` had uncommitted drafts for decoded opcode descriptors, addressing mode and exception tables, and instruction-byte fetching. The Pattern 5 addressing table was unfinished, and `fetch_pattern()` and `execute_instruction()` were still stubs. The CPU fetch/decode/execute loop remained incomplete.
