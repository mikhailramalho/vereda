# Find what a witness may name without printing function bodies

A correctness witness can state a loop invariant over a global only where the
global's name means that global. For this the front end asked Clang for its
whole syntax tree as JSON. Each line of that output is indented by its depth,
so deeply nested code prints gigabytes: 14 GB for one ECA task, 31 GB for
another. In the nightly run of 2026-12-24, 241 unreach-call tasks never reached
the verifier.

Since #2602 the front end makes the list only when a proof names a global, so
a run that finds a violation no longer pays for it. The measurements below
compare with main before that change. A proof that names a global still needed
the whole tree.

## What the verifier needs

- The globals declared before each function, with linkage and type.
- Which of them a declaration inside the function hides.

It does not need to know which functions have loops. That only kept the list
short, so the front end no longer looks.

The bitcode's debug information is not enough. It gives a global the line of
its definition, not of an earlier `extern` declaration. It lacks unused local
typedefs and enumerators, and locals that a `goto` or `switch` jumps over.

## What replaces the dump

Two small Clang outputs do: the same tree with `-skip-function-bodies`, and
`-ast-list`, the bare name of every declaration in source order. The first says
which names are at file scope, so what the second has between two of them is
inside the first one. A definition is told from its prototypes by the line in
the debug information. The list goes to the verifier once per file, not once
per function.

The listing recurses once per case label, and some drivers have 70,000, so it
runs with the largest stack the system allows.

The verifier counts the declarations in the function that share the global's
name. If the debug information has all of them, their scopes decide. If one is
missing, the global is not named. Clang can emit one variable several times, so
it counts their lines.

## Witnesses

The old and new lists were compared for every function with a loop, on 34 RERS
files (every problem of 2012, and `Problem102` and `Problem103`), 3,187
regression tests, among them all that write a witness, and 1,500 other
unreach-call tasks. They allow the same names everywhere. One file spells the
type of some arrays differently, which nothing reads. The old step cannot finish
on `witness_deep_nesting_safe` without a memory limit: it grew by about 250 MB
a second, past 170 GB. `Problem101` was left out of the comparison; the new
step takes 1.8 s on it.

Witnesses were compared on 220 runs of the regression tests that write one, and
on 221 sv-benchmarks tasks: 215 the nightly run solved in 15 s (unreach-call,
no-data-race and no-overflow, true and false) and the six below. The only
differences are in the new tests:

- `witness_hidden_global_safe`: main names a global that a local typedef,
  enumerator, static object or jumped-over local hides. These four wrong
  invariants are gone.
- `witness_hidden_repeated_safe`: the same for a typedef that follows an equally
  named local which Clang emits three times.
- `witness_deep_nesting_safe`: main loses its invariant under an 8 GB limit.

A correct invariant can be lost where a function repeats the global's name in
its own `extern` declaration, in a local structure's tag or field, or as a
parameter in a local prototype. The listing does not tell these from a
variable. None occurs in the 1,500 tasks.

## Measurements

Time to make the list:

| Input | Size | Before | After |
| --- | ---: | ---: | ---: |
| `loops/sum01-1` | 1 KB | 0.03 s | 0.04 s |
| `eca-rers2012/Problem16_label00` | 70 KB | 1.8 s | 0.09 s |
| `Problem05_label42+token_ring.13` | 409 KB | 12.0 s | 0.29 s |
| `lp8755` driver | 557 KB | 34.3 s, no list | 0.19 s |
| `pals_opt-floodmax.5.3` | 588 KB | 34.1 s | 0.42 s |
| `vfio-pci` driver (32_7a) | 2.5 MB | 62.1 s, no list | 0.46 s |
| `eca-rers2018/Problem18` | 58 MB | not run | 11.8 s |

Time and peak memory of the step, Python and Clang together:

| Input | Before | After |
| --- | ---: | ---: |
| `eca-rers2012/Problem08_label00` | 268 s, 891 MB | 5.2 s, 107 MB |
| `eca-rers2012/Problem09_label00` | 265 s, 1,027 MB | 4.3 s, 122 MB |

Whole runs with `--incremental-bmc --k-induction` and a witness, 60 s limit:

| Task | Verdict | Before | After |
| --- | --- | ---: | ---: |
| `lp8755` | true | 25.0 s | 0.6 s |
| `vfio-pci` 32_7a | true | 35.2 s | 2.6 s |
| `vfio-pci` 43_2a | true | 41.1 s | 2.6 s |
| `pals_opt-floodmax.5.1` lhb-reducer | false | 21.2 s | 7.6 s |
| `pals_opt-floodmax.5.3` lhb-reducer | false | 27.8 s | 8.9 s |
| `pals_opt-floodmax.5.4` lhb-reducer | false | 21.6 s | 7.7 s |

Against main at c71ff8d3f, which has #2602, both `vfio-pci` tasks reach the
60 s limit without a verdict when eight runs share the machine, and take 1.9 s
with this change. Five tasks of `eca-rers2012` keep their verdict and time.

## Not adopted

Data race witnesses still use the full tree. They need the start column of the
statement around each access. Neither the listing nor the debug information has
it: the listing has no positions, and debug information points at the operator.
No no-data-race task of that nightly run stopped in this step.

`-Wshadow` reports hidden globals with exact positions, but not those a typedef
hides.

Follow-up issues: none
