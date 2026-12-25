# Handlers the C library runs

`on_exit`, `at_quick_exit` and `ftw` were unknown functions: the call gave any
result and the handler it was given never ran, so an error in the handler was
missed (#2691, #2675). `atexit` had a model.

## What changed

`on_exit` now shares `atexit`'s list. The handlers run last first, before each
`exit` and each return of the entry function, and `on_exit`'s get the exit
status and their argument. `at_quick_exit` has its own list, which runs before
each `quick_exit`; `atexit`'s handlers do not run there (C17 7.22.4.7p2).

The other functions of the C library and POSIX that run a function they are
given (`ftw`, `nftw`, `tsearch`, `twalk`, `lfind`, `qsort_r`, `pthread_atfork`,
`fopencookie` and the like) share one treatment. `ir` puts a mark before the
call, and a walk that reaches the mark answers UNKNOWN. A null handler and a
handler without a body in the program get no mark. Running the handler on
arbitrary arguments was not adopted: a path or a tree node that is not a valid
object makes a correct handler fail. The mark is a call that the analyses
before the walk do not know, so they refuse to prove past it.

## The general rule, not adopted

The same mark on every call without a body that is given a function of the
program was measured on `ldv-*` tasks for unreach-call, 60 s each. Of 2000
tasks drawn at random, 61 have such a call, not counting `pthread_create`.
Without the rule 7 of the 61 get a verdict, all correct. "Direct" marks a
function given as an argument; "tables" also marks a global whose initial
value holds one.

| Task | Without | Direct | Tables |
| --- | --- | --- | --- |
| applesmc | TRUE | TRUE | UNKNOWN |
| nfsv2 | TRUE | TRUE | UNKNOWN |
| snd-seq-oss | FALSE | FALSE | UNKNOWN |
| janz-ican3 | FALSE | UNKNOWN | UNKNOWN |
| ms_block | FALSE | timeout | timeout |
| mspro_block | FALSE | timeout | timeout |
| port100 | FALSE | FALSE | FALSE |

The rule loses six of seven correct verdicts, and three when it sees only
direct arguments. Each task ran once, so the two timeouts may be noise. The
rule is therefore limited to library functions. A function in neither library
is still taken to call nothing, so an error in a handler given to it is still
missed.

## What is left

Handlers of `signal` and `sigaction` are #2637 and #2558. The `aio_*` calls and
`getaddrinfo_a`, which can start a function named in a `sigevent`, get no mark.

Follow-up issues: none
