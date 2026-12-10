# IR loading: costs that grow with program size, and fixed costs per run

Issue #1245 listed five costs in `src/ir/load.cpp` and `vereda.py` that were traced in
the code but not measured. Each was measured on the shape the issue gives, with
`--dump-ir-only` on the compiled bitcode (time and peak memory of loading alone) and
`perf` for attribution, and fixed only where it showed. The machine was loaded, so read
the ratios and the growth per doubling, not the seconds.

## lowerCalls: K indirect calls in one block

`p(); p(); ...` K times in main. `splitBasicBlock` was 49% of the run at K = 10,000,
and the dump was 17 MB at K = 2,500 because each tail was named after the tail before
it. The calls are now lowered last first, so each split moves only the instructions up
to the call lowered before it and every tail is named after the program's block.

| K      | before          | after          |
|--------|-----------------|----------------|
| 5,000  | 0.65 s, 68 MB   | 0.20 s, 57 MB  |
| 10,000 | 1.73 s, 92 MB   | 0.40 s, 78 MB  |

The dump at K = 2,500 is 2.3 MB. The third cost the issue names there, `compatible()`
over every address-taken function at each site, did not show: with 2,000 address-taken
functions no call can run and 10,000 call sites (20 million tests), `lowerCalls` is
0.6% of a 0.42 s load. No cache was added.

## writtenBeforeRead: a local written and read in N places

One query of the dominator tree per store and load of a scalar local. On N guarded
call sites (`if (c == i) { ret = g(i); if (ret) return ret; }`) the function and
`DominatorTree::dominates(Value, Instruction)` under it were 18.5% of loading at
N = 8,000; on a switch-based state machine 9.4%. A store earlier in the load's block
now decides by position, and otherwise only the outermost blocks holding a store
matter, which are disjoint ranges of the tree's depth-first numbers and are found by a
binary search. The whole Vereda suite ran once with both answers computed and an abort
when they differ; they never did.

| N      | before  | after   |
|--------|---------|---------|
| 8,000  | 5.92 s  | 4.86 s  |
| 16,000 | 22.92 s | 18.50 s |

The function is gone from the profile, but the load still grows four times per
doubling: 62% of what is left is `DominatorTree::dominates(BasicBlockEdge, BasicBlock)`
under InstCombine's value tracking, which asks, for each compare of `c`, about every
branch on `c` that might dominate it. On the state machine `keepAddressCompares` is
the other large part (#1235).

## stripUBAssumptions: a table of N structs

`struct { int a; int b; void *p; } tab[N]` with every entry different, and main
reading `tab[3].a`. The work list of every operand was the smaller part. The larger
one was not in the issue: when any expression in the module loses a flag (here the one
`getelementptr inbounds` in main), every operand of every global went through
`MapValue`, which records each constant it visits in a value map; that was 4.1 s of
5.9 s and 135 MB at N = 500,000 (the same table without the read in main loaded in
1.7 s). Constants without operands and globals are no longer listed, and a constant is
rebuilt and recorded only when one of its operands changed.

| N         | before           | after           |
|-----------|------------------|-----------------|
| 500,000   | 4.83 s, 531 MB   | 2.61 s, 395 MB  |
| 1,000,000 | 10.84 s, 1032 MB | 5.95 s, 749 MB  |

The IR is byte for byte the same on 182 programs, among them the new test
`global_nested_address_table`, whose table holds addresses inside nested aggregates.

## linkModels: a fixed cost per run

`int main(void){return 0;}`, 50 runs of the binary on its bitcode, mean wall time:
25.7 ms, against 13.8 ms with the models file moved away. The profile is flat: reading
every model body, five check passes over them, and freeing them. The models are now
read lazily, so the linker reads only the bodies it takes, and the checks run after
the link on the functions it added. Mean of 50 runs: 16.6 ms.

`--dump-ir-only` was compared between the binary before and after this change on the
178 `lib_` tests and 99 others with default flags, the `lib_` tests again with `-m32`,
and half of them each under the memsafety and no-overflow properties. Every function
body, declaration, global and attribute set is the same in all of them. In 77 of the
277 default runs the text differs in one way: a `__vereda_check_*` declaration, which
the linker used to bring in with the models, is now made by the check pass and so sits
at another place in the module, which renumbers the attribute groups.

One behaviour differs by design. A model that calls `memcpy` in a program defining its
own `memcpy` used to get a deref check before that call, because the check ran while
the model still called the models' `memcpy`; now the check pass sees the program's
function, with debug info, and leaves the access to the checks inside it, as it does
for the program's own calls.

## vereda.py

The same empty main end to end, 50 runs: about 130 ms, of which 62 ms is `main()`:
clang 17 ms, the binary 22 ms, `binary --version` 8.7 ms, `clang --version` 12.6 ms.
After the linkModels change the end-to-end mean is about 122 ms against 134 ms, with
more noise between rounds than that difference; the binary's own 9 ms is the solid
number.

The two version runs are a third of `main()` and were left alone, because no exact
replacement was found. The banner holds the commit and must be printed before the
compile lines, and the clang check must fail before anything is compiled. Options not
adopted: a banner file written by the build beside the binary (stale when a binary is
copied over another, as `tests.yml` does); taking clang's version from the name of its
resource directory (accepts a file that is not clang); starting both at once (no gain
on one core). `binary --version` itself is 7 ms of LLVM static initialisers, twice
per run.

Reading the source twice showed only in `mentions`, which decoded the file as text to
look for `fesetround`: 204 ms on a 19 MB source, about 10 ms per megabyte. It now
searches the bytes (64 ms, measured under load). The second read, in `physical_lines`,
is only for `.i` inputs and its cost is the linemarker regex (271 ms on 19 MB), which
is needed.

Follow-up issues: InstCombine's dominating-condition queries are quadratic in the
number of branches on one value (62% of loading at 8,000 guarded call sites; a
candidate for no upstream report without the user's OK). The two version runs of
`vereda.py` cost 21 ms per run and need a design decision (see above). `modelled()`
opens the models file a second time in its own context on every run; sharing one lazy
module with `linkModels` would save about a millisecond. The binary's start-up (7 ms
of static initialisers) is paid twice per run.
