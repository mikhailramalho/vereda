# Constructors and destructors in the verification entry

Issue #1529 exposed a wrong TRUE: a constructor wrote a global that main
checked, but verification started at the source main without executing the
initializer. Destructor assertions and cleanup were likewise absent. The two
LLVM appending arrays retained their functions without executing them.

The loader consumes these arrays when the selected entry is main. Constructors
run in increasing unsigned priority, with equal priorities retaining array
order. Destructors use the reverse order, including reversed array order for
equal priorities. Null entries are ignored. Both arrays are removed after
consumption; their associated-data operands have already served their LLVM
linker retention role.

A runtime main calls the constructors and source main, then dispatches normal
shutdown. The source main is inlined after input UB assumptions are stripped,
so induction sees its loops directly. The termination admission audit sees the
complete runtime call graph before that inlining. Recursive calls of source
main do not repeat startup or shutdown. Explicit non-main entries still verify
the selected function directly. --function aliases the existing --entry flag.

Constructors that accept arguments receive argc, argv and envp, as glibc calls
them. When source main has fewer arguments, the runtime entry supplies the
extra runtime parameters and uses the existing main-argument setup. Source
main receives exactly its own parameters, and its result is returned unchanged.
The runtime entry has its own main debug subprogram. Startup calls use main's
declaration line; the synthetic return and destructor dispatch use the source
return's line and column. The leak regression pins line 5, column 53, and the
review probe has the same location with and without a destructor.

Every use of the bodyless exit declaration, including function pointers, is
redirected to an internal adapter. It drains atexit handlers, dispatches the
destructor array, drains registrations made by destructors, and calls the
original exit model with the supplied status. abort, _Exit and quick_exit do
not run this shutdown path. A program-defined exit keeps its own behavior.
The adapter remains available while indirect library calls are being lowered.

The whole destructor array acts as one runtime exit handler, as glibc's fini
array dispatch does. Its started flag is set before calling its first member.
A destructor's nested exit therefore abandons that invocation: it neither
restarts the array nor resumes the remaining array members. Remaining atexit
registrations still drain, including handlers registered by that destructor.
A separate per-destructor cursor would be incorrect: the two-destructor native
probe exits without calling the second destructor after the first calls exit.
The existing atexit model already removes each registration before invoking
it, so nested exits continue through its remaining registrations correctly.

Destructor dispatch is inlined after handler insertion to avoid adding a call
layer to termination proofs. Cleanup and memtrack inspect memory after normal
shutdown, at the runtime entry's return, after source-main locals have ended
their lifetime. At exit the existing model still sees active frames.

The err, errx, verr and verrx library exits are exposed as the matching warn,
warnx, vwarn or vwarnx diagnostic followed by exit(status). This retains their
printing behavior while routing shutdown through the same adapter. A second
lowering handles calls made direct by function-pointer resolution. If the
program defines the diagnostic counterpart, that err-family call stays
unchanged, preserving its previous verification behavior. Calling that program
body as part of libc's err implementation would be wrong, and refusing the
unchanged call would introduce an unrelated UNKNOWN regression. This opt-out
survives both lowering phases, even if pruning removes the unused diagnostic
body in between.

This err-family change also applies to programs without constructors or
destructors: their err/errx exits now run atexit handlers and normal exit leak
checks. It intentionally changes verdicts outside the constructor scope. For
example, an allocation leaked at err/errx now fails valid-memcleanup, matching
the native leak, and an error in an atexit handler is now reached.

GNU error/error_at_line conditional exits and Rust's process-exit builtins need
separate models rather than this unconditional err-family transformation.

Regression coverage exercises priority ties, constructor state and arguments,
errors in startup and shutdown, direct and indirect exits, nested exits from
destructors, handlers registered during shutdown, abort and _Exit, cleanup,
memtrack locations, explicit entries, induction, and termination. Both pointer
widths are checked. The constructor-bound case reaches the inductive step and
is proved at bound 1. Native 64-bit Clang ASan+UBSan comparisons corroborate the
callback arguments, nested-exit statuses, and err-family shutdown behavior.

The imported constructor-bearing programs are the two bicycle cases and
34_llvm_01. The latter remains FAILED. The esbmc bicycle case remains UNKNOWN;
the nonz3 variant remains blocked by its unsupported context-bound flag. Other
constructor grep hits describe data structures rather than runtime attributes.

Follow-up issues: #1607 (err-family calls in a program that defines its own warn or warnx still skip the shutdown sequence).
