# Reject explicit proofs that skip module runtime code

The explicit-state interpreter began at the entry function and could prove
its finite loop safe while ignoring a constructor that calls `__VERIFIER_error`.
The ordinary walker already refused that unsupported startup code.

The shortcut now checks the existing IR runtime-code classification before
interpreting the entry. Constructors, destructors, ifunc resolvers, runtime
hook sections and module-level assembly decline the proof and return to BMC.
No startup execution or memory model is added.

Four constructor/destructor configurations change from false SUCCESSFUL to
UNKNOWN at 32 and 64 bits. Native controls abort at startup or normal exit.
Ordinary local and switch proofs remain successful. Direct IR controls cover
all runtime-hook forms and retain ordinary modules and globals.

Validation: 43 focused checks, 3,715 own tests and 14 active state/switch
imports pass. Five existing own tests remain skipped.

Fixes #1291. No performance gain is claimed.
