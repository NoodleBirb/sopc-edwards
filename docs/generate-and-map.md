# Runtime sequence construction

`generate(n)` creates an owned `Seq(int)` with n zero-valued elements.
`generate(n, f)` calls the unary function value f with indices 0 through n-1
and stores those results in order in a new owned sequence. The callback can
return Copy values or owned values, such as sequences, owning references, and
sum values. Each generated sequence has one inferred element type.

```text
zeros = generate(n);
squares = generate(n, (i) => i * i);
rows = generate(n, (i) => [i]);
```

These expressions belong inside otherwise valid SOP programs, with the usual
declarations. Length and callback expressions are evaluated once, in that order.
A negative length fails before callback-expression evaluation. Zero length is
valid: a supplied callback expression is evaluated, but its body is never called.
An undetermined result element type is rejected even for a zero length.

`map(&s, f)` borrows a sequence of Copy elements and produces a separate owned
sequence of the same length and element type. Its callback receives element
values, not indices. Function values are Copy, so sequences of compatible
function values can also be mapped. Sequences containing owned elements are
rejected. The Copy restriction is checked at concrete uses of generic helpers.

```text
values = generate(n, (i) => i + 1);
squares = map(&values, (x) => x * x);
```

An already-borrowed sequence parameter can be passed directly to Map. The borrow
protects the source throughout the operation, including callback-expression
evaluation. Both operations use existing function-value conventions; lambdas
retain their existing noncapturing scope rules.

Existing slicing creates an owned copy. Bind it before borrowing it for Map:

```text
batch = values[lo:hi];
squares = map(&batch, (x) => x * x);
```

Direct borrowing of `generate(...)` or `map(...)` is rejected, like direct
borrowing of sequence literals. Indexing or slicing their results is supported.
Existing move rules, temporary cleanup, and recursive destruction apply. Storage
is the existing length word followed by i64 element words. During construction,
only completed callback results are valid elements; callbacks never receive the
partly built result. Normal destruction receives a completed sequence.

New runtime errors are `NegativeLength`, `AllocationOverflow`, and
`AllocationFailure`. They report the source line and exit nonzero. Callback
errors use existing fatal-error behavior. Fatal termination does not unwind
partly constructed values; normal completion must remain leak-free.

## Demo

`demo5.top` generates 1 through runtime argument n. A range loop processes
two-element slices, squares each slice with Map, and sums the values. The final
singleton is included for odd lengths. A helper owns each batch and mapped
result, giving them a normal cleanup point on every iteration.

```bash
export TOPCLANG=/usr/lib/llvm-22/bin/clang  # use the clang matching your build
bin/build.sh demo5.top
./demo5 5     # Program output: 55
./demo5 0     # Program output: 0
./demo5 7     # Program output: 140
```

## Validation

```bash
cmake --build build --parallel 2
ctest --test-dir build -R '^D5|SOP_D5' --output-on-failure
bin/run-sop-d5-tests.sh --check
bin/run-sop-d5-tests.sh --junit /tmp/d5-runtime.xml
bin/run-sop-d5-memory-tests.sh --junit /tmp/d5-memory.xml
bin/runtests.sh -- -j 2 --junit /tmp/all-system.xml
```

The complete system runner includes D5. Memory checks require an environment
where LeakSanitizer can inspect processes; ptrace-based sandboxes prevent that.
The D5 memory runner checks successful executions. Fatal-error cases run
separately because failure-path cleanup is outside scope. Allocation failures
are deterministic: the harness replaces allocator references in the test module
and links a test-only failing allocator, without production hooks.

See `IMPLEMENTATION_INFO_D5.md` for implementation evidence and actual results.
