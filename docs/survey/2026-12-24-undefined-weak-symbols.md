# The address of an undefined weak symbol

A symbol declared `__attribute__((weak))` that no file of the program defines
is an `extern_weak` global in the IR. Its address is null unless a library
outside the program defines it. Vereda gave it an object with a non-null
address, so `if (&w == 0) reach_error();` was proved unreachable (#2638).

`resolveWeakDeclarations` in the `ir` stage now rewrites each such symbol
before any pass or analysis runs. A constant byte without an initializer,
`__vereda_defined.<name>`, says whether the symbol is defined elsewhere. Each
function that uses the address selects between the symbol and null by that
byte. The byte is unknown but never changes, so every use in a run agrees,
including uses in other functions, other threads and the induction step. The
symbol itself becomes an ordinary external one.

A direct call stays direct, after a null check (when dereferences are checked)
and an assumption that the address is not null. An initializer that holds the
address is also stored at the start of the entry function. Vereda answers
UNKNOWN when that variable is thread-local, or when the program calls or takes
the address of its entry function, since the store would then be missing or
repeated.

A weak symbol that the C library models define, or a function LLVM or Vereda
knows as a library or verifier function, always has an address.

Threads: the check that every shared access has valid storage refused constants
without an initializer. It now admits them for reads, as their value is
the same at every read. This also gives a verdict to threaded programs that
read an `extern const` object.

A variable written at program start was the other design considered. It would
need the same care for a recursive entry function at every use, and the
induction step would have to learn that it does not change.

| Program | Before | After |
| --- | --- | --- |
| null address of data, function or initializer reaches an error | SUCCESSFUL | FAILED |
| access or call without a test | SUCCESSFUL | FAILED |
| all uses agree; guarded access and call | SUCCESSFUL | SUCCESSFUL |
| weak symbol defined in the program, another file or a model | SUCCESSFUL | SUCCESSFUL |

Follow-up issues: none
