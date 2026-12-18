# Three wrong FALSE answers in the 2026-12-18 BenchExec run

The nightly run on 89c52dcaf answered FALSE on three tasks labelled TRUE,
where 47e6c214d had timed out:

| Task | Property |
|---|---|
| goblint-coreutils/instrumented_interval_nohup_comb | no-overflow |
| goblint-coreutils/instrumented_nohup_comb | no-overflow |
| ldv-linux-3.14/linux-3.14_complex_emg_linux-kernel-locking-spinlock_drivers-net-wan-lmc-lmc.cil | unreach-call |

## nohup: the label is wrong

Both counterexamples end at `1 << (unsigned long)c % 32` in
`quotearg_buffer_restyled` (instrumented_nohup_comb.i 51572:106,
instrumented_interval_nohup_comb.i 51670:106), with `c` a byte of the command
name whose low five bits are all set. For such a byte the shift is
2^31, which `int` cannot hold: C17 6.5.7p4 makes it undefined, and SV-COMP's
no-overflow property counts a signed result outside its type. The native
programs, built with `-fsanitize=undefined` and run as `./nohup _` (a command
that does not exist, so nohup quotes its name in the error message), stop at
the same line and column: "left shift of 1 by 31 places cannot be represented
in type 'int'". No stub or forced input is needed. Vereda's traces reach the
shift with `c = 255`, through the external `mbrtowc` and `iswprint` returning
values a Latin-1 locale gives; `_` (95) reaches it in the C locale. Vereda is
right; nothing changes.

## lmc: Vereda was wrong

The trace takes the spinlock in `lmc_driver_timeout`, calls
`lmc_running_reset`, and in `lmc_reset` calls `(*sc->lmc_media->init)(sc)`
(line 9913). `sc` comes from `dev_to_hdlc(dev)->priv`, where `dev` is the
result of the bodyless `alloc_hdlcdev`, so `sc->lmc_media->init` is an
arbitrary pointer. Vereda dispatched it to `lmc_driver_timeout` itself, which
takes the lock again and reaches the error.

The read of `priv` is not what makes the path undefined. `dev_to_hdlc` reads
3312 bytes into `dev`, past `sizeof(struct net_device)` (3120), but `dev` is
the external's object, whose size the program does not fix (the kernel's
`alloc_hdlcdev` allocates the private area behind the device). The earlier
reduced replay, whose stub allocated only `sizeof(struct net_device)`, made
that read look out of bounds. What makes the path undefined is the call:
`init` has type `void (*)(lmc_softc_t *)` and `lmc_driver_timeout` is
`void (struct net_device *)`, so calling one through the other is undefined
(C17 6.5.2.2p9), and `-fsanitize=function` stops there. Every path to the
error goes through such a call, so the TRUE label stands and Vereda must not
answer FALSE.

Cause: `lowerCalls` (src/ir/load.cpp) dispatches a call through an unknown
pointer to every address-taken function of the call's LLVM type. With opaque
pointers `void (struct net_device *)` and `void (lmc_softc_t *)` are one LLVM
type, `void (ptr)`.

Fix: vereda.py compiles C with `-fexperimental-call-graph-section`, which makes
clang name each function's C type (`!callgraph`) and each indirect call's
(`!callee_type`), as `-fsanitize=function` compares them. When `lowerCalls`
guesses targets from all address-taken functions, a pointer equal to a
function of the same LLVM type but another C type now ends the path with an
assumption instead of calling it. Explicit target sets keep the converted
calls CBMC allows, and IR without the names (`.ll` tests, Rust, the C models)
keeps every function of the LLVM type. Ending the path instead of calling an
unknown target keeps github_8097_fnptr_recursion_bound passing: it calls `f2`
through a pointer of another type, which `-fsanitize=function` also reports,
and its other target gives the expected answer.

C counts an enum as compatible with its underlying integer type, but clang's
names differ; such a call (through `void (*)(unsigned)` to a
`void (enum e)`) is cut off too. `-fsanitize=function` reports it as well.

### First bad commit

`git bisect` between 47e6c214d and 89c52dcaf, counting a FALSE within 300 s as
bad (89c52dcaf answers in 104 s), names fa2552fee (Limit optional frame
queries and finish failing base cases, #2069). Its parent runs out of time with
the same dispatch: that commit only made bound 3 cheap enough to reach, and the
dispatch is older.

### Results

| | before | after |
|---|---|---|
| lmc | FALSE (104 s) | no answer (runs out of an 8 GB limit at bound 3) |
| fnptr_struct_type | FALSE | TRUE |
| fnptr_struct_type_false | FALSE | FALSE |

On 30 ldv-linux unreach-call tasks (15 labelled FALSE, 15 TRUE, a seeded
sample), 60 s each, the same binary with and without the clang flag gave the
same verdicts: 2 FALSE, 1 UNKNOWN and 27 without an answer in time. The
regression tests about function pointers, callbacks, handlers and drivers
(871) pass.

The twin tests fnptr_struct_type and fnptr_struct_type_false differ only in
which handler has the call's C type; natively, with the forced pointer, the
first runs clean and the second traps in reach_error.

Follow-up issues: none
