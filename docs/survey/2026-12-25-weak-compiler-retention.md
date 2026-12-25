# Weak addresses in data nothing reads

The difference between the termination results of 51662789714 and
51737267461 includes 13 lost nontermination results in
`ldv-linux-3.4-simple` (#2727). Twelve timed out and one ran out of memory.
Each has a private constant containing an undefined weak symbol's address
converted to an integer. The compiler keeps that constant in
`llvm.compiler.used`, but the program never reads it.

#2694 represents a weak address by a choice made once per symbol. For a
global initialized from it, the loader writes the chosen value in the entry
function before the program runs. That put a `ptrtoint` in the input of the
repeated-state audit. All 13 runs on main `f355d3d0b` reported that refusal
and gave no answer.

A global that nothing can read during a run needs no choice, so the loader now
leaves its initializer alone. It follows the users of the global through
constants and through other private globals. The global is unread when every
chain ends in such a global or in `llvm.compiler.used`, however many there are
and however they nest. A use in a function, an alias, external linkage, linker
retention (`llvm.used`), a section or list the loader runs, a name in inline
assembly, or any module assembly means that something may read it, and then the
entry function stores the choice as before. An earlier version accepted only a
constant with one use, in an array used by the retention list alone; the walk
covers that case and takes no more code.

A section with a C identifier for a name can also be read between the linker's
`__start_` and `__stop_` symbols. The program only declares those, so their
contents are already unknown and include null.

The repeated-state audit is unchanged.

With the options of the nightly runs (`-m64 --incremental-bmc --k-induction`,
termination), main `f355d3d0b` gives none of the 13 drivers an answer in 60
seconds. With the fix all 13 report FALSE_TERMINATION, each in under 0.5
seconds of wall time including compilation.

The tests read a retained address directly, through a private table, through a
pointer passed to a function, from a constructor, from another file and from
inline assembly; all reach the error on the null choice, also when compiled and
run with ASan and UBSan. Three more check the loaded IR for the stores that must
stay and those that must go. Removing any one condition of the walk makes at
least one of them fail.

Follow-up issues: none
