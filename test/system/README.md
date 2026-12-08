# System Tests

For D5 Generate/Map cases, run `bin/run-sop-d5-tests.sh` and
`bin/run-sop-d5-memory-tests.sh` with `TOPCLANG` set to the matching clang.
The ordinary `run.py` suite includes D5 runtime cases; `--exclude-sop-d5`
omits them when isolating earlier regressions. The manifest is
`sop-d5-cases.json`; its test IDs trace to `REQUIREMENTS5.md`. See
[the language guide](../../docs/generate-and-map.md) for the demo and commands.

System tests compile TOP programs with `topc`, link them against the runtime
library, execute them, and compare output or exit codes against golden
reference files.

## Running

From the repository root:

```bash
TOPCLANG=/path/to/clang ./bin/runtests.sh -s -- -j 2
```

Or directly (from any directory):

```bash
TOPCLANG=/path/to/clang python3 ./test/system/run.py
```

`TOPCLANG` must point to the clang binary used to link `.bc` bitcode with the
runtime library (e.g. `/opt/homebrew/opt/llvm/bin/clang`).

The runtime library (`build/rtlib/top_rtlib.bc`) is built automatically by
`bin/runtests.sh`. When running `run.py` directly, build it first:

```bash
cmake --build build --target top_rtlib
```

## Test categories

### `selftests/`

Self-contained TOP core-feature programs that exit 0 on success and non-zero on failure.
Each program encodes its own expected behavior (no external oracle needed).
Every program is run twice: once normally and once with `-do`, which disables
optimization.

Golden reference files:
- `*.top.pppt` — expected output of `topc --psource --ptype`
- `*.top.ast.txt` — expected ASCII AST output (`topc --past=ascii`)
- `*.top.pc.type` — expected type+constraint output (`topc --ptype --constraint`)
- `*.top.pc.cg` — expected call-graph constraints (`topc --pcallgraph --constraint`)
- `*.top.pc.ownership` — expected ownership/move constraints (`topc --pownership --constraint`)
- `*.top.pc.borrow` — expected borrow constraints (`topc --pborrow --constraint`)

### `soundness/` (explicit only)

A generated, bounded-exhaustive grid of about 1,550 ownership programs with
expected verdicts derived from the ownership rules. Not run by default; run it
with `run.py --soundness` (or `bin/runtests.sh -s -- --soundness`). See
`soundness/README.md`.

### `iotests/`

Programs that read input from `argv[1]` and produce output on stdout.
Expected output is stored in `*.expected` files named
`<program>-<input>.expected`.
Programs that use TOP's `input` expression instead of `main` parameters can
provide stdin with a same-stem `*.stdin` fixture next to the `*.expected` file.

Golden reference files:
- `fib.ppps`   — expected output of `topc --psource --psym fib.top`
- `fib.top.ll` — expected human-readable LLVM IR (`topc --asm`)
- `fib.top.callgraph.dot` — expected call graph dot output (`topc --pcallgraph`)
- `linkedlist.top.dot` — expected AST visualizer output
- `main.top.ll` — expected default assembly output
- `unwritable`  — zero-byte file kept non-writable; used to test the
  "failed to open output file" error path. **Do not delete or chmod this file.**

`*error.top` files are TOP programs expected to produce a non-zero exit from
`topc` (e.g. programs with type errors). The test verifies that `topc` rejects
them.

### `polytests/`

TOP programs that exercise the polymorphic type inference extension.
Each is compiled and run similarly to `selftests`, and the pretty-printed type
output is diffed against a `*.pppt` golden reference.

### `leak/`

TOP programs intended for memory-leak analysis (Valgrind / AddressSanitizer).
These files are **not yet run automatically** — they are inputs for future CI
integration. See `docs/test-analysis.md` item SYS-3 for details.

## Regenerating golden reference files

When a deliberate change to compiler output is made, regenerate the affected
reference files:

```bash
# Source + inferred types for a selftest
topc --psource --ptype test/system/selftests/<name>.top > test/system/selftests/<name>.top.pppt

# Type constraints
topc --ptype --constraint test/system/selftests/<name>.top > test/system/selftests/<name>.top.pc.type

# Call-graph constraints
topc --pcallgraph --constraint test/system/selftests/<name>.top > test/system/selftests/<name>.top.pc.cg

# Ownership / move constraints
topc --pownership --constraint test/system/selftests/<name>.top > test/system/selftests/<name>.top.pc.ownership

# Borrow constraints
topc --pborrow --constraint test/system/selftests/<name>.top > test/system/selftests/<name>.top.pc.borrow

# Assembly output
topc --asm test/system/iotests/fib.top -o test/system/iotests/fib.top.ll

# Call graph
topc --pcallgraph --output-dir test/system/iotests test/system/iotests/fib.top

# AST visualizer
topc --past --output-dir test/system/iotests test/system/iotests/linkedlist.top
topc --past --output-dir test/system/selftests test/system/selftests/ptr4.top
topc --past=ascii --output-dir test/system/selftests test/system/selftests/ptr4.top
```

Commit the updated reference files alongside the compiler change.

## SOP Deliverable 4

D4 test cases, requirement links, and the memory-safety matrix are recorded in
`REQUIREMENTS4.md`. `sop-d4-cases.json` supplies the executable case manifest.

After building `topc`, `top_rtlib`, and `codegen_unit_tests`, set `TOPCLANG` to
the matching clang and run from the repository root:

```bash
bin/run-sop-tests.sh --check
bin/run-sop-tests.sh --semantic-only
bin/run-sop-tests.sh --junit /tmp/sop-d4.xml
bin/run-sop-memory-tests.sh --junit /tmp/sop-d4-memory.xml
ctest --test-dir build -R '^SOP[ _]D4' --output-on-failure
```

`TOPC` selects an alternate compiler build; `RTLIB` selects its runtime directory.
The memory script instruments all valid D4 programs and enables leak detection.
The runtime-failure suite is separate: it requires successful compilation/linking,
the expected diagnostic category and nonzero exit, and no later source output.
A compiler rejection or crash is a failed test, not an expected runtime failure.

`bin/runtests.sh` includes new self-checks, runtime-failure cases, and CTest tests.
To isolate preexisting system regressions, run:

```bash
python3 test/system/run.py --exclude-sop-d4 --junit /tmp/top-regressions.xml
```

D4 lowering is implemented; these tests check generated behavior and LLVM structure.
