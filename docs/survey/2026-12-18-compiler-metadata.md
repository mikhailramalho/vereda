# Compiler retention, debug information and Vereda

On main `2bcc43869`, retaining a dead function changed thread-model
selection and indirect dispatch. Two separate experiments on stripped IR
lost memory errors. The regular C front end preserved the debug information
and found both errors. This investigation complements #2068 and does not
measure the arbitrary-pointer optimization there.

## Retention lists

On Linux x86-64, Clang 23.1.6 emitted `@llvm.compiler.used` for the
`used` attribute in these inputs. This is an appending global in section
`llvm.metadata`. It has ordinary IR operands. In each pair I deleted only
the list from otherwise identical IR, leaving the referenced definitions
in place. I also renamed the list to `@llvm.used`, which has stronger
retention requirements extending to linking. Both lists produced the
same observed results here. That agreement does not justify ignoring
either list in general, especially with assembly or externally used symbols.

| Probe | List removed | List present |
| --- | --- | --- |
| Uncalled static helper calls pthread_create, main returns 0 | TRUE for termination and valid-memcleanup | UNKNOWN for both, unsupported thread property |
| External function pointer, only compatible internal function calls reach_error | TRUE, zero checks | FALSE_REACH, one check |
| Local pointer selects either of two safe functions | TRUE | TRUE |
| Local selection includes the error function | FALSE_REACH | FALSE_REACH |
| Uncalled helper uses strlen | Only main defined | Helper and strlen model also defined |
| Entry-only scalar assigned 42 | Promoted away | Global and store remain |
| Main reads a retained initialized array and reaches the error | FALSE_REACH | FALSE_REACH |
| Unrelated static array, main loses a malloc result | FALSE_MEMTRACK | FALSE_MEMTRACK |

The C front end reproduced the termination and three dispatch pairs by
toggling the attribute in source. The open dispatch case uses an undefined
external `fp`. The extra branch demonstrates target overapproximation.
There is no assignment of the internal function to `fp` in the source.
The counterexample does not establish a concrete execution of a linked
program, and the baseline warns about an unknown target. The closed
controls distinguish a real possible target from mere retention.

* In `src/ir/load.cpp`, `pruneUnreachable` marks both lists and follows
  initializers and function operands. A surviving use of `pthread_create`
  suffices for `needsThreadModel`, even in a dead helper. `linkModels`
  sees surviving declarations. The extra list user fails the plain-use
  test in `promoteEntryGlobals`.
* Indirect lowering falls back to compatible address-taken functions
  when `onlyFunctions` cannot determine the targets. The fallback
  includes list references. In the open probe the prepared IR contains
  an equality guard and a direct call to `hidden` only with the list.
* `Memory::allocateGlobals` and `Memory::initialise` in
  `src/memory/memory.cpp` allocate surviving globals and store their
  initializers, including the list. Address-taken functions also receive
  code objects. The unrelated array did not rescue the lost allocation.
  The data and live-call controls show why pruning a retained definition
  still needs a separate audit of actual uses.

For a cost control I varied the number of otherwise unused functions
returning distinct integers, with a single open indirect call. At 64 and
256 functions, prepared IR gained 64 and 256 direct calls respectively
from zero. Median Vereda total time over five runs went from 8 to 22 ms
and 12 to 73 ms with either list. All runs returned TRUE with zero checks.
This measures preparation and walking overhead on synthetic inputs.
It gives no estimate of solver cost on real projects.

## Debug attachments and compiler identity

I used `--property valid-memsafety --unwind 3` for the memory probes.
Removing only the global's `!dbg` attachment preserved instruction
locations and reproduced the effects of `opt -strip-debug`.

| Probe | With global debug info | Without global debug info |
| --- | --- | --- |
| Read index 3 of a two-element global using a volatile index | FALSE_DEREF, one failed check | TRUE, zero checks |
| Copy a malloc pointer into a global character array | FALSE_MEMTRACK, one failed check | TRUE, one passed check |
| Store a malloc pointer in a global pointer | TRUE | TRUE |

These changes occur before witness reporting. The checks selected by
the driver are identical. `Memory::allocateGlobals` treats a defined global
without debug variables or `global unnamed_addr` as
unchecked model storage. `Memory::outOfBounds` skips it. The stripped
IR still contains the global load. The same allocation path assigns
typed roots only with debug variables. The leak scan filters out
nonpointer slots of typed roots but preserves pointer provenance in
untyped storage. This explains the change in the leak check's result.
The default `vereda.py` runs agreed with the debug-enabled column.

Two independent controls separate reporting from check generation.

* A direct `reach_error()` stayed FALSE_REACH with and without debug
  information. With `--witness`, full stripping lost the target source
  location, so Vereda declined to write the violation YAML.
* Removing only named metadata `!llvm.ident` left debug information intact
  for `int x,y; int main(){return &x < &y;}`. Under the default checks
  one failed same-object check became zero checks and success.
  `compiledByClang` in `src/ir/load.cpp` gates `checkPointerRelations`
  on this producer identification. This is a C interpretation of Clang
  IR. Generic LLVM pointer comparisons need not carry that C obligation.

## Reproduction

Use a Release build with the models and the matching LLVM bin directory.
Run from the repository root.

```sh
cmake --build build --target vereda models -j10
python3 docs/survey/2026-12-18-compiler-metadata.py /path/to/llvm-23/bin
```

The [probe script](2026-12-18-compiler-metadata.py) prints the temporary
directory containing the sources, input IR, prepared IR, logs and witnesses.
Each IR row gives the exit code, SV-COMP verdict if selected, check count
when printed, direct calls to numbered scale functions, and median total
seconds. The source rows give the exit code and verdict. Results cover
these small LP64 probes and the named properties only.

Follow-up issues: #2212
