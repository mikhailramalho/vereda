# Constant subscripts of global arrays (#1447)

On main at `cca6b3aed` both known-bug loads report SUCCESSFUL. Clang
23 folds the original subscript before emitting the GEP. Its byte offset
is four in both the bad case and the legal read of `g[1]`. Reading the GEP
flags or the debug location cannot distinguish the two.

For C pointer checks under the default and valid-memsafety properties,
request clang's array-bounds trap. Clang evaluates the guard while it
still has the declared array extent and the original subscript. A failed
constant guard followed by a constant address inside a global gets a
source-located array bound check. The address can be the bare global
when the byte offset wraps to zero. The check describes the source bound
because a failed guard need not imply arithmetic overflow, for instance
when the subscript crosses into a neighbouring field.

Leaving every sanitizer branch in the CFG would duplicate variable
bounds checks and change loop recognition. The loader removes the
dedicated guard splits, deletes dead comparisons and rejoins the
continuations before processing the program. A probe reading `g[2]` and
summing `g[i]` for eight iterations had identical prepared main
instructions with and without the sanitizer after stripping metadata.
The original GEP and ordinary memory checks still handle dynamic
indices and accesses outside the global object.

Both promoted loads and the new zero-offset stores fail on their
respective targets. The legal reads and disabled pointer-check cases
succeed on ILP32 and LP64. Valid-memsafety reports FALSE_DEREF for
the original LP64 example. The targeted CTest run covering index wraps,
array loops, summaries, pointers, globals and memory properties had
573 passes, 93 skips and no failures.

The check relies on a dedicated clang trap and a folded global operand
at the continuation. A static pointer initializer gets no executable
guard at all. Its separate reproducer still reports SUCCESSFUL.

Follow-up issues: #1953.
