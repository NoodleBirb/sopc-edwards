## Goal and Motivation
The goal is to introduce a new sequence generator and map function built into the language. One of my qualms with SOPC right now is the lack of dynamic sequences, and this attempts to reconcile that. Without dynamic sequences, I see little point in even using sequences when they're more complicated than multiple variables, other than for simple looping. Similar to generate, the function `map` will allow us to easily apply a function over a borrowed sequence, allowing for even more usability for more complex code interactions.

## What Changes
New keywords `generate` and `map` will be added. This will have to be routed through the parsing -> code generation pipeline to ensure it acquires functionality throughout the language. 
The following will now be accepted:
```
s = generate(4, f);
s2 = map(&s, (i) => i+1);
```
and
```
s = generate(3, (i) => i + 1);
s2 = generate(3, (i) => [i + 1, i + 2]);
```
The following will be rejected:
```
s = generate(-1, f);
```
and
```
s = map(s, (i) => i + 2);
s1 = map(s1, (i) => alloc (i+2));
```

## Claim
This extension adds a generator function that, at runtime, creates a sequence of n elements following a function f, and a separate map function that, at runtime, creates a new sequence s of #s elements based on a borrowed sequence and a function f.

## Compiler Phases Affected
Parsing, Frontend, Type/Ownership Analysis, and Code Generation.

## Test Plan
T1: Test that `generate(4, f);` and `map(&s, (i) => i*i)` parses.
T2: Test that the construction of the AST for generate and map is of the expected output; to be defined in requirements.
T3: Show that attempting to use incorrect arguments or missing arguments does not compile. Incorrectly typed arguments fail type checking, and missing arguments fails parsing.
T4: Show that a sequence generated of < 0 fails at runtime.
T5: Show that at runtime, a sequence literal and a generation which should create the same literal are equivalent.
T6: Show that something that isn't a function/lambda will result in a type error.
T7: Show that generate/map cannot be used as an L-Value.
T8: Show that all owned references in a generated sequence are destroyed.
T9: Show that the AST successfully builds generate and map; to be defined in requirements.

## Risks and Non-Goals
A risk with this plan is ensuring memory safety when the length of an allocated sequence is unknown until runtime. This is necessary in order to make the functionality work, but it still stands as a roadblock to figure out.
A non-goal is dealing with memory-unsafe behavior on program termination.

## Size
The assumed size of this project is similar to that of D3/D4. This means I expect around 1200+ lines of code written as an uncertain estimate.