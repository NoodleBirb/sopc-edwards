# Deliverable 5 Requirements

## Parsing

**R1 — Keywords.** The parser shall recognize `generate` and `map` as language keywords introducing their respective expressions.

**R2 — Generate syntax.** The parser shall accept `generate(expr)` and `generate(expr, expr)` as expressions, following existing expression-composition rules.

**R3 — Map syntax.** The parser shall accept `map(expr, expr)` as an expression, following existing expression-composition rules.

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

### Pretty Printing

**R9 — Generate printing.** A Generate node shall print as `generate(x, f)` when `func` is present and as `generate(x)` when `func` is `None`.

**R10 — Map printing.** A Map node shall print as `map(s, f)`.

**R11 — Child-expression printing.** Child expressions shall retain their existing pretty-printing rules.

### Weeding

**R12 — Assignability.** Generate and Map nodes shall not be permitted as the left-hand side of an assignment.

**R13 — Borrowability.** A borrow expression whose operand is a Generate or Map node shall be rejected during weeding. This includes `&generate(n)`, `&generate(n, f)`, and `&map(s, f)`.

### Symbols and Scopes

**R14 — Existing scope rules.** Generate and Map expressions shall introduce no new scopes. Existing symbol-resolution rules shall apply to their argument expressions.

### Phase Boundary

**R15 — Deferred analysis and lowering.** Type checking, ownership analysis, lowering, and code generation for Generate and Map shall be specified in later stages.

### Pretty-Print Round Trips and AST Inspection

**R16 — Pretty-print round trips.** Parsing and building an AST from pretty-printed source containing Generate or Map shall preserve the AST structure. Pretty-printing the rebuilt AST shall produce the same text.

**R17 — AST inspection.** `--past` shall display Generate and Map using the structures specified in R6 and R7, following existing AST inspection conventions.

## Type Checking and Ownership

### Types

**R18 — Generator callback.** `generate(n, f)` shall require `n` to have type `int` and `f` to have type `function(int) => α`. The resulting expression shall have type `Seq(α)`. Both Copy-class and Own-class element types shall be permitted, subject to existing sequence restrictions.

**R19 — Default generator.** `generate(n)` shall require `n` to have type `int` and shall produce a result of type `Seq(int)`.

**R20 — Mapping.** `map(s, f)` shall require `s` to have type `borrow&Seq(α)`, with `α` classified Copy. The callback shall have type `function(α) => α`, and the resulting expression shall have type `Seq(α)`.

**R21 — Type errors.** The compiler shall reject compilation with a type error when an argument has an incompatible type or a callback has an incompatible type or number of parameters.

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

**R31 — Undetermined generated element type.** After type inference, Generate shall be rejected if its sequence element type remains undetermined by the available typing context. Existing restrictions on insufficient type information for destruction shall continue to apply.
