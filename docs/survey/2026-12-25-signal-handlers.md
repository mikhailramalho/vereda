# Signals a program sends itself

`signal` and `raise` were unknown functions, so an installed handler never ran
and an error in it, or after it, was missed (#2637, #2558). The same held for a
handler named in the `sigevent` of `aio_*` and `getaddrinfo_a` (#2701).

## What changed

`models/signal.c` keeps the handler of each signal. `raise`, `kill` to the
program's own process id and `pthread_kill` run it before they return, and
`abort` runs SIGABRT's before the program ends. As the models are linked before
any analysis, every proof sees the handler run.

The rules are glibc's. `signal` has BSD behaviour: the handler stays installed
and its signal waits while it runs. A program compiled for strict ISO C calls
`__sysv_signal`, which resets the handler first and blocks nothing. A signal
with the default action ends the program, except SIGCHLD, SIGCONT, SIGURG and
SIGWINCH, which do nothing.

The answer is UNKNOWN where a handler of the program could run and the model
does not cover it: after `alarm`, `setitimer`, `fork`, `sigqueue` and the like
when the signal has a handler; when a signal is sent after the program changed
its signal mask; for SA_SIGINFO, a longjmp out of a handler, a process that stops while SIGCONT has a handler, a handler of SIGABRT after an assert that is not itself checked, and
programs with threads. A `sigevent` that asks for a thread, or for a signal
with a handler, gives UNKNOWN too.

A signal from outside can arrive at any point. Vereda does not consider that,
as SV-COMP does not. A program that installs a handler and has no call that
sends a signal is therefore left as it was, with no model linked. For this,
code the entry function cannot reach is dropped first, and a handler read from
memory counts only if the address of some function of the program is kept
somewhere.

While a handler runs, its signal waits. Keeping that in a global that each
`raise` writes made an inductive step start with an unknown value, and the
proof of the safe variant of #2637 failed. `ir` now picks a form of the model
that writes nothing when only `signal` installs handlers and no handler can
send a signal. With `sigaction`, or a handler that raises, bounded checking
works but k-induction over a loop that raises gives no proof.

## Cost

Twenty sv-benchmarks tasks that call `signal`, `sigaction`, `raise` or `kill`
were drawn at random from the 55 found outside Juliet and run for 60 s with
their own property.

| Tasks | Before | After |
| --- | --- | --- |
| env (3), valid-memsafety | FALSE, 49 to 59 s | FALSE, 50 to 57 s |
| csplit, split, valid-memsafety | timeout | timeout |
| dd, nohup, tail, unreach-call | timeout | timeout |

A first version linked the models into env too, because its dead code calls
`kill` and its live code reads handlers back with `sigaction`; all three then
timed out. The two rules above came from that.

## What is left

`abort`, `alarm` and the other calls that only get a call in front are not seen
when called through a pointer. SIGPIPE from a write is taken to come from
outside.

Follow-up issues: none
