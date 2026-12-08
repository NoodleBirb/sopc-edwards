# Deliverable 5 Writeup

*CS 4620 — Runtime Sequence Generation and Mapping*

## Proposal Versus Implementation

Initially, Own class elements were out of scope for the generate function. This was a decision initially made under the assumption that allocating memory at runtime would be difficult, but ownership rules turned out to work out fine.

The proposal also initially failed to address partial constructions, callback failures, runtime lengths of zero, and why we built Map in. Partial constructions were handled safely by keeping unfinished results private. Callback failures were decided to terminate execution. For fatal failures, however, construction cleanup was not handled in order to avoid increasing the scope of the project.

For runtime lengths of zero, we decided to allow it assuming that the type could be inferred. This decision was made for possible future extensions with dynamic sequences, and to allow checking for zero length sequences depending on the code. Lastly, Map being built in was decided to avoid complex generate functionality, and to ensure that the functionality was readily available since it's extremely powerful when working with Sequences and Slices.

## Invariant

The compiler guarantees that while sequences are being constructed via map or generate, the result cannot be accessed. This ensures that user code never touches uninitialized results before construction completes, and that destruction doesn't attempt to destroy owned values that have yet to be initialized.

## Implementation Evidence

Code generation enforces the construction invariant through `CodeGenVisitor::constructSequence` in [SOPCodeGen.cpp](src/codegen/SOPCodeGen.cpp). For callback-based construction, it allocates storage, creates a loop starting at index zero, and stores each callback result before advancing the index. The callback receives only the index for Generate or a source element for Map, without access to the unfinished result. The sequence value becomes available to the enclosing expression in `construct.done`, after the loop finishes. One-argument Generate instead uses the zero-initialized integer storage supplied by `calloc`. The shared `allocateSequence` helper checks allocation-size overflow and allocation failure before storing the length header.

Semantic analysis supplies the information needed for normal ownership and cleanup. `TypeInference::run` in [TypeInference.cpp](src/semantic/types/TypeInference.cpp) rejects Generate results whose element type remains undetermined, including when the length is zero. `DestructionPlan::build` in [DestructionPlan.cpp](src/semantic/ownership/DestructionPlan.cpp) recognizes Generate and Map as producers of owned values and records either an ownership transfer or temporary cleanup. Existing type-directed destruction handles owned elements once construction completes. These semantic checks establish cleanup obligations; the generated control flow ensures those obligations operate on completed results.

T41 in [SOPD5CodegenTest.cpp](test/unit/codegen/SOPD5CodegenTest.cpp) inspects the generated LLVM IR for both owned-element generation and Map. It checks the callback-result store, the placement of the result in the completion block, and that result reads and sequence destruction occur only after that block. T24 and T29 in [SOPD5SemanticTest.cpp](test/unit/semantic/SOPD5SemanticTest.cpp) cover accepted owned results and rejected undetermined types. T42/T46 in [literal-equivalence-owned.top](test/system/d5/literal-equivalence-owned.top) compare nested generated contents with explicit construction and exercise normal recursive cleanup under sanitizers. Fatal callback failure follows the existing exit path rather than these normal cleanup paths.

## Tradeoff and Limitation

The main tradeoffs deal with cleanup after fatal error, copy-only Map, built-in map vs generate map, and constructing a fresh result.

Cleanup after a fatal error was decided to not be done considering there was no infrastructure in place already in the compiler. Extending this seemed out of scope, though it would be something to add in the future.

Copy-only Map was done because it simplifies map without generating new issues of ownership and ensures that the source is preserved.

Building map into the compiler was done in order to avoid having to extend lambdas to be capturing when making map. If lambdas were capturing, then using generate as map would be possible, but I elected to just take the sequence as an argument instead for a separate function.

Constructing a fresh result was done to ensure ownership and the values of the original sequence from map are preserved. Though this is memory inefficient, the safety cannot be overlooked, and resulted in me making this decision.

## Test Effectiveness

The tests target specific plausible implementation errors:

- **Exposing or destroying an unfinished result:** T41 checks that the result is made available in `construct.done` and that result reads and destruction occur after that block. Moving those operations into the construction loop would fail the IR checks. T36/T37 also check callback traces and completed contents for Generate and Map.
- **Accepting negative lengths or checking them too late:** T40's [negative-before-function.top](test/system/d5/negative-before-function.top) prints `101` while evaluating the length and would print `202` while selecting the callback. The runtime oracle requires a `NegativeLength` diagnostic, nonzero termination, and only the `101` trace. Treating the length as zero or evaluating the callback expression before rejecting it would fail.
- **Continuing after a callback failure:** T45's [generate-callback-failure.top](test/system/d5/generate-callback-failure.top) constructs two owned elements, then fails on index two. The oracle requires the trace `0, 1, 2` and an execution-error diagnostic with nonzero termination. Further iterations or the following `999` output would fail the test. This checks termination behavior, without requiring cleanup of the partial result after fatal failure.
- **Skipping stores or mishandling owned results:** T42/T46 compare generated nested sequences with an equivalent literal, checking both lengths and element contents. Missing or incorrect stores can cause a content mismatch; sanitizer runs additionally detect leaks and invalid frees during successful execution.
- **Accepting a result without enough type information:** T29 rejects `generate(0, (i) => [])` as well as its nonempty counterpart, while accepting a callback whose result type is known. This catches an implementation that skips element-type validation merely because no callbacks will execute.

The requirements and test identifiers provide traceability. They do not prove exhaustive coverage; runtime checks, semantic rejection tests, IR inspection, and sanitizers provide complementary evidence.

## Regression Evidence

The existing TOP and SOP tests all still pass, providing regression evidence for the behavior covered by those tests. Runtime validation exercised both optimized and unoptimized modes. The following checks passed:

| Validation | Result |
| --- | --- |
| Complete CTest suite | 636/636 |
| Complete system suite | 416/416 |
| D5 sanitizer checks | 30/30 |
| Existing D4 memory checks | 74/74 |
| Demo checks | 24/24 |

The complete suite can be reproduced with `bin/runtests.sh -- -j 2`. The D5 and D4 memory checks use `bin/run-sop-d5-memory-tests.sh` and `bin/run-sop-memory-tests.sh`, respectively, with `TOPCLANG` set to the matching clang. Sanitizer runs check successful executions; cleanup after fatal errors remains outside scope.

## Bug Analysis

During implementation, `generate(3, (i) => [i])` was incorrectly rejected because the sequence literal's element type appeared undetermined. The callback is inferred as a generic function: `[i]` depends on the type of its parameter `i`. Generate supplies integer indices, so using the callback determines the result as `Seq(Seq(int))`. However, the existing literal validation rejected unresolved type variables in the generic callback definition, even when its use supplied enough information.

The correction in `TypeInference::run` in [TypeInference.cpp](src/semantic/types/TypeInference.cpp) permits literal type variables tied to the containing function's parameters. Generated results must still have determined element types, and unanchored empty literals remain rejected. T24 in [SOPD5SemanticTest.cpp](test/unit/semantic/SOPD5SemanticTest.cpp) verifies the accepted nested-sequence type. T29 verifies that the empty owned-result case is accepted when typed, while callbacks returning `[]` remain rejected for both zero and nonzero lengths.
