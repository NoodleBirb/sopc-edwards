# Deliverable 5 Requirements

## Parsing

**R1 — Keywords.** The parser shall recognize `generate` and `map` as language keywords introducing their respective expressions.

**R2 — Generate syntax.** Generate shall accept exactly one or two argument expressions, in the forms `generate(expr)` and `generate(expr, expr)`. Any other number of arguments shall be rejected during parsing. Accepted forms shall follow existing expression-composition rules.

**R3 — Map syntax.** Map shall accept exactly two argument expressions, in the form `map(expr, expr)`. Any other number of arguments shall be rejected during parsing. Accepted forms shall follow existing expression-composition rules.

**R4 — Precedence.** During parse-tree construction, Generate and Map expressions shall bind more tightly than sequence indexing and slicing. An index or slice following their closing parenthesis shall apply to the completed Generate or Map expression. Argument expressions shall retain their existing precedence rules.

**R5 — Phase boundary.** Arguments shall be syntactically valid expressions. Parsing shall not check their types, ownership classes, or runtime values.

## AST Building

### AST Construction and Traversal

**R6 — Generate structure.** A Generate node shall have the following structure:

```text
Generate:
  len: expr
  func: expr | None
```

The `len` child shall be present. The `func` child shall be present when supplied in the source and shall be `None` when omitted.

**R7 — Map structure.** A Map node shall have the following structure:

```text
Map:
  seq: expr
  func: expr
```

Both children shall be present.

**R8 — AST compatibility.** Generate and Map nodes shall inherit the existing AST construction and traversal interfaces and rules. When Generate's `func` is omitted, no callback child subtree shall be constructed, and traversal shall skip that absent child.

**R9 — AST inspection.** `--past` shall display Generate and Map using the structures specified in R6 and R7, following existing AST inspection conventions.

### Pretty Printing

**R10 — Generate printing.** A Generate node shall print as `generate(x, f)` when `func` is present and as `generate(x)` when `func` is `None`.

**R11 — Map printing.** A Map node shall print as `map(s, f)`.

**R12 — Child-expression printing.** Child expressions shall retain their existing pretty-printing rules.

**R13 — Pretty-print round trips.** Parsing and building an AST from pretty-printed source containing Generate or Map shall preserve the AST structure. Pretty-printing the rebuilt AST shall produce the same text.

### Weeding

**R14 — Assignability.** Generate and Map nodes shall not be permitted as the left-hand side of an assignment.

**R15 — Borrowability.** A borrow expression whose operand is a Generate or Map node shall be rejected during weeding. This includes `&generate(n)`, `&generate(n, f)`, and `&map(s, f)`.

### Symbols and Scopes

**R16 — Existing scope rules.** Generate and Map expressions shall introduce no new scopes. Existing symbol-resolution rules shall apply to their argument expressions.

### Phase Boundary

**R17 — Deferred analysis and lowering.** Type checking, ownership analysis, lowering, and code generation for Generate and Map shall be specified in later stages.

## Type Checking and Ownership

### Types

**R18 — Generator callback.** `generate(n, f)` shall require `n` to have type `int` and `f` to have type `function(int) => α`. The resulting expression shall have type `Seq(α)`. Both Copy-class and Own-class element types shall be permitted, subject to existing sequence restrictions.

**R19 — Default generator.** `generate(n)` shall require `n` to have type `int` and shall produce a result of type `Seq(int)`.

**R20 — Mapping.** `map(s, f)` shall require `s` to have type `borrow&Seq(α)`, with `α` classified Copy. The callback shall have type `function(α) => α`, and the resulting expression shall have type `Seq(α)`.

**R21 — Type errors.** Arguments or callbacks with incompatible types shall cause a type error and rejection of compilation.

### Ownership

**R22 — Existing sequence restrictions.** Generated and mapped sequences shall obey existing sequence ownership and borrow-storage restrictions. Borrowed references shall not be stored as sequence elements.

**R23 — Construction ownership.** Generate and Map shall produce new owned sequences. Ownership of callback results placed into sequence elements shall follow the same rules as placing those results into a sequence literal.

**R24 — Map borrow lifetime.** The source sequence's borrow shall remain valid throughout the Map operation. Existing borrow-protection rules shall apply throughout that lifetime.

**R25 — Normal cleanup.** Generate and Map results shall follow existing sequence rules for ownership transfer and normal cleanup, including recursive destruction of Own elements and cleanup of unnamed results.

### Generic Functions

**R26 — Generic Copy restriction.** A generic function containing Map may retain an unresolved element type during analysis. The Copy restriction shall be preserved and checked at concrete call-site instantiations. An instantiation with an Own-class element type shall cause a type error and rejection of compilation.

### Inspection

**R27 — Type inspection.** `--ptype` shall display the inferred types of Generate and Map expressions and their callbacks, consistent with R18–R20 and existing type-inspection conventions.

**R28 — Ownership inspection.** `--pownership` and `--pownership --constraint` shall report Generate and Map results according to existing sequence conventions, including ownership classification, transfers, and applicable destruction-plan information.

**R29 — Borrow inspection.** `--pborrow` shall report accepted Map source borrows using existing borrow-inspection conventions. With `--constraint`, the output shall identify their use by Map and their originating owners.

### Callback Analysis

**R30 — Callback analysis.** Implicit callback calls performed by Generate and Map shall participate in existing call-target and function-effect analysis. Their arguments and results shall follow ordinary function-call typing, ownership-transfer, and cleanup rules, as if the callbacks were called explicitly to produce sequence-literal elements.

### Undetermined Element Types

**R31 — Undetermined generated element type.** After type inference, Generate shall be rejected if its sequence element type remains undetermined by the available typing context, including for zero-length results. A callback defined generically shall be permitted when its return type is determined at its use site. Existing restrictions on insufficient type information for destruction shall continue to apply.

### Phase Boundary

**R32 — Deferred code generation and lowering.** Code generation and lowering for Generate and Map shall be deferred to a later phase.

## Code Generation and Runtime

### Generate Evaluation

**R33 — Length evaluation.** Generate shall evaluate its length expression exactly once and retain the resulting length for construction.

**R34 — Callback-expression evaluation.** When a callback is supplied and execution reaches its evaluation, Generate shall evaluate the callback expression exactly once and retain the resulting function value for construction. This evaluation shall occur after the negative-length check succeeds.

**R35 — Evaluation order.** Generate shall evaluate the length expression first, then the supplied callback expression, before invoking the callback to construct elements.

**R36 — Callback execution.** On normal completion, `generate(n, f)` shall invoke the evaluated callback exactly `n` times, supplying indices `0` through `n - 1` in increasing order.

### Map Evaluation

**R37 — Source evaluation.** Map shall evaluate its source expression exactly once and retain the resulting borrowed sequence reference for mapping.

**R38 — Callback-expression evaluation.** Map shall evaluate its callback expression exactly once and retain the resulting function value for mapping.

**R39 — Evaluation order.** Map shall evaluate the source expression first, then the callback expression, before invoking the callback to construct elements.

**R40 — Callback execution.** On normal completion, Map shall invoke the evaluated callback once per source element, in increasing index order, passing each element's value to the callback.

### Empty Results and Default Initialization

**R41 — Empty results.** Generate shall accept a length of zero, and Map shall accept an empty source sequence, provided their type and ownership requirements are satisfied. Each shall produce an empty sequence without invoking a callback. Argument expressions shall still be evaluated according to R33–R39.

**R42 — Default initialization.** `generate(n)` shall produce a sequence of `n` integer elements, each initialized to zero.

### Runtime Errors

**R43 — Negative lengths.** After evaluating the length expression, Generate shall check whether the resulting length is negative. A negative length shall cause a runtime error and termination with a nonzero exit status before the callback expression is evaluated.

### Construction Safety

**R44 — Complete construction.** Generate and Map shall make their result available to the enclosing expression or statement only after every element has been initialized.

**R45 — Uninitialized elements.** During construction, uninitialized element slots shall not be read or destroyed as valid sequence elements.

### Result Contents and Storage

**R46 — Generated contents.** On normal completion, Generate shall produce a sequence of length `n`. When a callback is supplied, the element at index `i` shall contain the result of invoking that callback with `i`.

**R47 — Mapped contents.** On normal completion, Map shall produce a sequence with the same length as its source. Each result element shall contain the callback result for the source element at the corresponding index.

**R48 — Sequence storage and compatibility.** Each Generate and Map evaluation shall create fresh result storage using the existing sequence representation and storage rules. Results shall support existing sequence operations according to their types and ownership restrictions.

**R49 — Map source preservation.** Map shall store transformed values in its separate result sequence without writing those results back into the source. The source's ownership shall remain with its existing owner.

### Callback Failure

**R50 — Callback failure.** Runtime errors during callback execution shall follow existing error-reporting and termination behavior. No subsequent callbacks or source operations shall execute. Cleanup of outstanding allocations before fatal termination shall not be required.

### Compiler Integration

**R51 — Compiler integration and compatibility.** Generated code shall follow existing function-call conventions and pass LLVM verification. Optimized and unoptimized execution shall satisfy the same runtime requirements. Existing sanitizer support and TOP/SOP behavior shall be preserved, and preexisting tests shall continue to pass.

### Allocation Errors

**R52 — Allocation-size overflow.** Before allocating sequence storage, Generate and Map shall check that the required storage size, including the length header and element storage, can be represented without arithmetic overflow. An overflowing size calculation shall cause a runtime error and termination with a nonzero exit status before allocation or access to that storage.

**R53 — Allocation failure.** If allocation of result-sequence storage fails, Generate or Map shall report a runtime error and terminate with a nonzero exit status before attempting to access that storage.

## Scope and Non-Goals

Generate supports both Copy-class and Own-class elements. Map is a built-in operation over borrowed sequences of Copy-class elements and preserves the element type. Capturing lambdas and guaranteed cleanup of outstanding allocations during fatal termination are outside the scope of this extension.

## Test Plan

### Parsing

The expressions below shall be embedded in otherwise syntactically valid programs. These tests shall inspect parsing results and parse structures without requiring AST construction, type checking, or ownership analysis. The table describes planned tests, not completed test results.

| Test | Behavior to verify | Expected result | Requirements |
| --- | --- | --- | --- |
| T1 — Keywords and valid forms | Parse `generate(5)`, `generate(5, f)`, and `map(&s, f)`. | Accepted. The parse structure shall explicitly recognize Generate and Map as their respective language constructs, rather than treating them as ordinary function calls to identifiers named `generate` or `map`. | R1–R3 |
| T2 — Generate argument count | Parse `generate()` and `generate(5, f, x)`. | Both rejected during parsing. | R2 |
| T3 — Map argument count | Parse `map()`, `map(&s)`, `map(&s, f)`, and `map(&s, f, x)`. | Only the two-argument form is accepted. | R3 |
| T4 — Generate followed by indexing | Inspect the parse structure for `generate(5, f)[3]`. | The Index construct contains Generate as its sequence operand and `3` as its index. | R4 |
| T5 — Generate followed by slicing | Inspect the parse structure for `generate(5, f)[1:3]`. | The Slice construct contains Generate as its sequence operand, with bounds `1` and `3`. | R4 |
| T6 — Map followed by indexing | Inspect the parse structure for `map(&s, f)[3]`. | The Index construct contains Map as its sequence operand and `3` as its index. | R4 |
| T7 — Map followed by slicing | Inspect the parse structure for `map(&s, f)[1:3]`. | The Slice construct contains Map as its sequence operand, with bounds `1` and `3`. | R4 |
| T8 — Deferred argument checking | Parse `generate([3], 5)` and `map(5, [42])`. | Both accepted during parsing despite incompatible argument types. | R5 |
| T9 — Deferred weeding | Parse assignments targeting both Generate forms and Map, and direct borrows of those expressions. | Accepted during parsing; assignment and borrow restrictions are deferred to weeding. | R5 |
| T10 — Missing commas | Parse `generate(5 f)` and `map(&s f)`. | Both rejected during parsing. Keeping both expressions while omitting their separating comma does not form a valid single argument expression. | R2, R3 |
| T11 — Statement semicolons | Parse assignments and return statements containing each Generate form and Map, both with and without the required terminating semicolon. | Statements with their required semicolon are accepted. Statements missing it are rejected under existing statement-syntax rules. | R2, R3 |

### AST Building

These tests shall use otherwise valid program syntax and valid declarations where symbol processing is required. Each rejection case shall isolate its intended weeding or symbol error. Type checking, ownership analysis, lowering, and code generation shall remain deferred for these stage-specific checks.

| Test | Behavior to verify | Expected result | Requirements |
| --- | --- | --- | --- |
| T12 — AST structures and locations | Construct one-argument Generate, two-argument Generate, and two-argument Map from source. Inspect fields, child order, and starting source locations. | Each node has the specified structure. Generate has `len` before a supplied `func`; Map has `seq` before `func`. One-argument Generate has `func: None`. Child expressions retain their structure, and each new node preserves its starting line and column under existing conventions. | R6–R8 |
| T13 — Traversal and absent callback | Traverse each new node form using the existing traversal interfaces. | Children are traversed left to right under existing post-order rules. One-argument Generate contributes no callback child node and produces no traversal visit for the absent callback. Its Generate node and length subtree are still visited normally. | R6, R8 |
| T14 — AST regression | Rerun existing AST construction and traversal tests. | Existing AST interfaces and behavior retain their expected results. | R8 |
| T15 — Pretty-print format | Print assignments and return statements containing both Generate forms and Map, including nested expressions and arguments containing lambdas, arithmetic, and indexing. | The required Generate and Map formats are produced, and nontrivial child expressions retain their existing formatting and grouping. Each enclosing statement prints exactly one terminating semicolon; nested Generate and Map expressions introduce no internal semicolons. | R10–R12 |
| T16 — Pretty-print idempotence | Print, reparse, and rebuild each new expression form, including nontrivial child expressions. Print the rebuilt AST again. | Rebuilt AST structure is equivalent, and the second printed output is identical to the first. | R13 |
| T17 — Assignment targets | Weed assignments targeting both Generate forms and Map. Also weed assignments of those results to ordinary variables. | Generate and Map assignment targets are rejected during weeding. Assigning their results to ordinary variables remains accepted. | R14 |
| T18 — Borrow operands | Weed `&generate(n)`, `&generate(n, f)`, and `&map(s, f)`. Also bind generated and mapped results to variables and borrow those variables in permitted contexts. | Direct borrows of Generate and Map are rejected during weeding. Borrowing variables holding their results remains accepted under existing rules. | R15 |
| T19 — Symbols and scopes | Rerun existing symbol and scope tests, and check variable references and lambda parameters inside Generate and Map arguments. | Argument identifiers resolve in the enclosing scope, lambda parameters resolve in their existing lambda scopes, undeclared names are rejected, and existing capture restrictions remain enforced. No new scope is introduced by Generate or Map. | R16 |
| T20 — AST phase boundary | Build ASTs for `generate([3], 5)` and `map(5, [42])` in valid program contexts. | AST construction succeeds without requiring compatible argument types, ownership validation, lowering, or code generation. | R17 |
| T21 — AST inspection | Inspect `--past` output for both Generate forms and Map. | The displayed layout matches the specified node fields and child order. One-argument Generate has no callback child node. | R6, R7, R9 |

### Type Checking and Ownership

| Test | Expected behavior | Requirements |
| --- | --- | --- |
| T22 — Generate length types | Accept integer lengths for both Generate forms. Reject sequence-valued and function-valued lengths with type errors. | R18, R19, R21 |
| T23 — Generate callback types | Accept compatible function values. Reject integer and sequence values as callbacks, and functions with incompatible parameter types or numbers of parameters. | R18, R21 |
| T24 — Generated element types | In separate cases, accept callbacks returning integers, nested sequences, owning references, and function values. Infer the corresponding `Seq(α)`. Confirm that callback-omitted Generate has type `Seq(int)`. Existing borrow-storage restrictions remain enforced. | R18, R19, R22 |
| T25 — Map source types | Accept borrowed sequences with compatible Copy elements. Reject integers, functions, unborrowed sequences, and borrows of non-sequence values as sources. | R20, R21 |
| T26 — Map callback types | Accept compatible callbacks preserving the element type. Reject integer or sequence callbacks, incompatible parameter types or numbers of parameters, and callbacks returning a different element type. | R20, R21 |
| T27 — Map element classes | Accept Copy-element sequences, including integers and function values. Reject sequences containing Own elements, including nested sequences and owning references. | R20 |
| T28 — Generic Map restrictions | Permit generic definitions whose Copy restriction can be checked at use sites. Accept concrete Copy instantiations and reject Own instantiations. | R26 |
| T29 — Undetermined generated type | Reject Generate when its element type remains undetermined after inference, including for zero-length generation. Accept generic callbacks whose result type becomes known at use. | R31 |
| T30 — Named ownership and inherited restrictions | A variable receiving a generated or mapped sequence is Own and gains the corresponding cleanup obligation. Existing move, use-after-move, live-owner overwrite, and borrow-storage restrictions remain enforced. | R22, R23, R25 |
| T31 — Unnamed-result cleanup plans | Untransferred unnamed Generate and Map results appear in the destruction plan at their appropriate cleanup points. Transferred results are accounted for by their recipients without duplicate cleanup. | R25, R28 |
| T32 — Map borrow lifetime | Mapping retains source ownership and protects its lifetime throughout the operation. Reject conflicting source moves while that borrow is active. | R24 |
| T33 — Semantic inspection | Type views show expected sequence and callback types; ownership views show Own results, transfers, and cleanup plans; borrow views identify Map's source borrow and originating owner. | R27–R29 |
| T34 — Ordinary callback analysis | Callback invocations participate in ordinary call-target, typing, ownership-transfer, and cleanup-effect analysis, consistently with equivalent explicit calls. | R30 |
| T35 — Deferred allocation overflow | Accept a nonnegative length representable as an SOP integer whose required sequence storage would overflow. Semantic checking succeeds; the runtime overflow requirement applies later. | R17, R18, R32, R52 |

### Code Generation and Runtime

Evaluation-count and evaluation-order tests shall use observable traces from argument expressions and callbacks. Construction inspection shall complement runtime checks of completed results. Successful memory-lifecycle cases shall run under sanitizers; fatal-error cases shall follow the specified failure policy without requiring cleanup of outstanding allocations. Allocation-failure tests shall use controlled failure of result-storage allocation rather than depend on exhausting available memory.

| Test | Expected behavior | Requirements |
| --- | --- | --- |
| T36 — Generate evaluation | Observable traces show one length evaluation, one supplied callback-expression evaluation, and exactly `n` callback invocations with increasing indices. Their order matches the requirements. | R33–R36 |
| T37 — Map evaluation | Traces show one source evaluation, one callback-expression evaluation, and one callback invocation per element in increasing index order. | R37–R40 |
| T38 — Empty results | Both Generate forms accept zero length, and Map accepts an empty source, when semantic requirements are satisfied. Results are empty. Supplied callback expressions are evaluated once, but callback bodies are not invoked. | R41 |
| T39 — Default initialization | One-argument Generate produces the requested length, with every element equal to zero. | R42 |
| T40 — Negative lengths | Compilation succeeds, then execution reports a runtime error and exits nonzero before callback-expression evaluation or result initialization. No subsequent source operation executes. | R43 |
| T41 — Construction safety | Runtime traces show construction completing before subsequent result use. Generated-code inspection shows initialized elements being stored before the result becomes available, without treating unfilled slots as valid elements for reading or destruction. | R44, R45 |
| T42 — Generated-content equivalence | Compare lengths and element contents against an equivalent literal containing explicit callback calls with the same indices. Cover Copy and Own results. | R46 |
| T43 — Mapped-content equivalence | Compare lengths and element contents against an equivalent literal containing explicit callback calls on the corresponding source values. | R47 |
| T44 — Storage independence | Repeated generation creates independent storage. Map creates storage separate from its source. Permitted mutations demonstrate independence, and mapping preserves source contents and ownership. | R48, R49 |
| T45 — Callback failure | Fail during construction after some successful callbacks. Existing runtime-error behavior applies: nonzero termination, no later callbacks, and no subsequent source operations. Fatal-error cleanup is not required. | R50 |
| T46 — Memory lifecycles | Successful cases exercise generated Own elements, ownership transfers, and unnamed generated/mapped results. Sanitizer runs show correct cleanup without leaks, invalid frees, or double frees. | R23, R25, R48, R51 |
| T47 — Integration regression | Generated modules pass LLVM verification and link correctly. Optimized and unoptimized cases behave consistently; existing TOP/SOP and D4 memory tests continue passing. | R51 |
| T48 — Allocation-size overflow | A representable integer length passes semantic checking, but its overflowing storage-size calculation causes a runtime error and nonzero termination before allocation or invalid storage access. | R52 |
| T49 — Allocation failure | A controlled failure of result-storage allocation causes a runtime error and nonzero termination before accessing the failed allocation. | R53 |

## Implemented Test Artifacts

The tables above define expected behavior. The following files implement the
test-plan groups; completed execution results and reproduction commands are
recorded in [IMPLEMENTATION_INFO_D5.md](IMPLEMENTATION_INFO_D5.md).

| Area | Test-plan groups | Implementation |
| --- | --- | --- |
| Parsing and AST building | T1–T21 | [Frontend tests](test/unit/frontend/SOPD5FrontEndTest.cpp) |
| Type checking and ownership | T22–T35 | [Semantic tests](test/unit/semantic/SOPD5SemanticTest.cpp) |
| Code generation and runtime | T36–T49 | [Runtime manifest](test/system/sop-d5-cases.json), [fixtures](test/system/d5/), and [runner](test/system/sop_d5.py) |
| Construction and sanitizer IR inspection | T41, T47 | [Codegen tests](test/unit/codegen/SOPD5CodegenTest.cpp) |
| Integration and inherited behavior | T14, T19, T47 | Existing CTest and complete system suites, plus the D4 memory runner |

`bin/run-sop-d5-tests.sh --check` verifies test-plan identifier coverage across
the unit-test tags and runtime manifest. The normal system runner includes D5;
`bin/run-sop-d5-memory-tests.sh` checks successful D5 executions with sanitizers.
