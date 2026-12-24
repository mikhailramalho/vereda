# getopt: argv's permutation and each option's argument rule

Issue #1547. The light getopt model (2026-12-11-comm-option-parser.md) let
optarg be null for an option that requires an argument, and let a bodyless call
write argv and every string it reaches. In coreutils-v8.31's uniq_3args_ok and
join_3args_ok, valid-memsafety then failed at a null optarg that glibc never gives.

## The change

A short option's rule comes from optstring when its bytes are known: a walker
intrinsic maps the returned character to no, required, optional or absent, the
first occurrence winning as in strchr. A long option's rule is its has_arg. optarg
is an argument for a required one, null for none, and either otherwise. An
optstring the walk does not know allows both.

Where argc is a positive constant and argv's object holds that many elements, the
walker gives argv[1..argc-1] any order through a network of free swaps, about
argc log2 argc of them, and leaves argv[0], argv[argc] and the strings alone. Any
other argc keeps the bodyless call.

The network is in the walker and not in the model's C. As a C loop it counted
against --unwind, so an argc above the bound failed the model's own unwinding
assertion, and an argc of 1000 ended UNKNOWN. It was also slow to solve: three
calls with an argc of 20 took over 120 s, against about 1 s now.

## What glibc also does

The model was compared with glibc 2.42's getopt, __posix_getopt, getopt_long and
getopt_long_only, call by call: the result, optind, optopt, optarg, the flag,
longindex and argv's order must be one the model can give. All vectors of up to two
arguments from 45 words, with 22 optstrings, and random ones of up to four, gave
37.9 million calls, with and without POSIXLY_CORRECT, and none outside the model.
Calls where glibc itself crashes or reads past a string are left out. A search over
all orders shows the network reaches each one for an argc of 3 to 10. For 400 random
programs Vereda itself was asked whether glibc's run is possible, and it always was.

The comparison found three things, now modelled:

- An element the program left null is the argument of the option before it, so a
  required argument can be null.
- getopt_long_only takes a long option's val of -1 for "not a long option". It
  goes on to a short one in the next element and keeps the optarg it has set.
- With optind past argc, glibc parses the elements there and can move them.
  main's model kept optind where it was: getopt_optind_past_argc_fail was
  SUCCESSFUL on main.

When the program changes optind or argc between two calls, 720,790 of 25.2 million
calls stay outside the model, against 2,161,226 for main's. None of them was allowed
by main's model. They are glibc's __nextchar and arguments taken from beyond argc.

## Results

valid-memsafety on the three tasks, with a 180 s limit:

| task | main | now |
| --- | --- | --- |
| comm_3args_ok | FALSE_MEMTRACK, line 51584, 20 s | FALSE_DEREF, line 176443, 11 s |
| uniq_3args_ok | FALSE_DEREF, line 178805, 17 s | FALSE_DEREF, line 153718, 52 s |
| join_3args_ok | FALSE_DEREF, line 51799, 34 s | no verdict |

join's walk takes about as long as on main (10 s). The solver then does not finish
the first bound, in 600 s either. On main it stopped at the spurious null optarg.

40 tasks that call getopt (20 of coreutils-v8.31, 12 of busybox-1.22.0, 8 of
goblint-coreutils), 84 runs over valid-memsafety, no-overflow and unreach-call,
with a 60 s limit. Neither build proves any of them. Besides the three above:

| task | label | main | now |
| --- | --- | --- | --- |
| comm ko_243 uaf | false | FALSE_MEMTRACK, 21 s | FALSE_DEREF, 13 s |
| uniq ko_257 uaf | false | FALSE_DEREF, 14 s | FALSE_DEREF, 39 s |
| env_3args_ok | false | FALSE_DEREF, 52 s | FALSE_DEREF, 36 s |
| env ko_617 uaf | false | FALSE_DEREF, 53 s | no verdict (49 s in a second run) |
| cut_3args_ok | false (memtrack) | FALSE_MEMTRACK, 28 s | no verdict (FALSE_DEREF at 261 s) |

cut_3args_ok loses a verdict that agreed with its label. main reported the leak at
the getopt_long call, where the bodyless call overwrote argv's pointers; glibc
loses none. The other runs give the same answer on both builds. Over the bounds
both builds finished in the 60 s runs, the walk and solve times add up to 440 s on
main and 478 s now. uniq's two runs account for 54 s more; the busybox tasks that
looked slower did not stay so when repeated.

uniq's FALSE is right and its label is wrong: natively, `uniq --group=X a b` dies
at the same line, 153718. comm's FALSE is not, and getopt is not its cause. usage()
prints program_name, which is argv[0], after calls without a body
(fputs_unlocked, error) that the walker lets rewrite the string. With a body for
these calls the first bound gives no violation. #971 has the missing bodies. 2,500
random argument vectors each for comm and join ran natively under ASan without an
error.

A concrete argc costs what the walk needs to find each element's targets:

| argc | main | now |
| --- | --- | --- |
| 20 | 0.01 s | 0.03 s |
| 100 | 0.02 s | 1 s |
| 200 | 0.02 s | 6 to 8 s |
| 1000 | 0.02 s | over 60 s |

## Tests

Each new test's expectation was checked natively under
-fsanitize=address,undefined. comm_compare_partitions and comm_print_havoc need
argument bytes that a call has rewritten, which getopt no longer does there, so
they call a bodyless function instead. getopt_symbolic_argc_fail and
getopt_symbolic_argc_safe cover an argc the walk does not know.

Of #1547's four points, the argument rule is done, except for an optstring the
walk does not know. The permutation and the null argv[argc] are exact for a concrete
argc only. longopts is still not read up to the chosen entry, and __nextchar is not
modelled.

Follow-up issues: #1547, #971
