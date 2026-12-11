# comm: a light model of getopt, getopt_long and getopt_long_only

Issue #1514, coreutils-v8.31/comm_3args_ok (LP64, no-overflow, `--incremental-bmc`).
Main reported FALSE_OVERFLOW at `argc - optind < 2`. getopt_long had no body and no
model, so the walker let the call write any value to the extern global optind; the
counterexample needs optind near INT_MIN, which no real parse of four arguments gives.

## A full model, dropped

The first model followed glibc's posix/getopt.c closely: the three orderings, the
argument rule of each option kind, optind never going back except on a -1, strchr's
scan of optstring and the scan of longopts up to the chosen entry, and argv[1..argc-1]
permuted with distinct sources, as glibc's exchange does. It was right on 18 tests, but
the permutation needs loops over argc, and the scans need loops over the strings:

- comm_3args_ok gave no answer in 300 s, with or without `--k-induction`. Bound 1
  walked in 15.6 s and solved in 5.7 s, and was too small for the optstring scan.
- ESBMC's github_9391_success (`main(int argc, char **argv)`, argc with no bound) went
  from SUCCESSFUL to a 300 s timeout: no bound ever completes a loop over argc.
- Writing the permutation as two block rotations with memcpy and memmove of symbolic
  length was slower still (bound 1 did not solve in 120 s), and the array-loop summary
  did not take the rotation written as a loop.

## The light model

`models/getopt.c` has no loop. Each call reads optstring[0], and optstring[1] after a
leading '+' or '-', as glibc does on every call, then gives:

- for argc < 1, -1 with optind unchanged and the parser's last optarg and optopt,
  as glibc returns before touching them;
- with argc > 2, where glibc may run its exchange, argv passed to a bodyless function,
  which the walker lets write argv's object, and what its pointers reach, with pointers
  to those objects, as it did for the bodyless getopt; argv[0] is put back after it.
  glibc exchanges under PERMUTE (no leading '+' or '-', not `__posix_getopt`;
  POSIXLY_CORRECT is not read, which only allows more), and under the other orderings
  once a -1 since the parser's initialisation has left a "--" range open, so the model
  keeps three flags: initialised, PERMUTE, and a -1 seen;
- optind in 1..max(argc, optind), an incoming 0 counting as 1. It may go back: glibc
  restores the first operand at the end of a permuted parse or after a "--";
- optarg null, or a pointer into argv[i] for some i in 1..argc-1 (glibc points it at
  an element, or past "-o" or "--name=" in one), within that object;
- with longopts, possibly an entry with a non-null name within the longopts object:
  its val, or 0 after storing val through its flag, with *longindex its index, or '?'
  (':' after a leading ':') with optopt its val;
- otherwise any nonzero char value but ':' unless optstring starts with ':' (this
  covers -1, '?', 1 for an operand in order and every option character), with optopt
  the parser's last value or any char;
- errno any value after '?' or ':', where glibc may print.

optind, opterr, optopt and optarg keep their weak definitions with glibc's initial
values, so a program declaring them extern sees 1, 1, '?' and null, and one defining
them keeps its own.

## Results

- comm_3args_ok gives no FALSE. With `--incremental-bmc`, bound 1 solves in 3.3 s and
  bound 3 in 82.6 s (both too small for the program's own strchr loop), and the walk of
  bound 5 is stopped at 300 s. `--k-induction` takes the same path (bound 3 in 51.6 s)
  and runs out of a 4 GB memory limit walking bound 5 after 279 s. Main gave FALSE in
  1.3 s.
- github_9391_success stays SUCCESSFUL, in 0.56 s against main's 0.03 s. The program
  never reads argv, so on main nothing loaded from it; reading argv[i] for optarg
  brings main's argv objects into the formula.
- Every existing test that mentions getopt or optind keeps main's verdict. Of the new
  getopt tests, main gets six wrong that the model gets right (empty, freed optstring,
  index, long contract, long overflow safe, posix); both get
  getopt_longopts_unterminated_fail wrong.

## What each part costs

Measured on github_9391_success (main 0.03 s) and on the bound 3 solve of
comm_3args_ok with `--incremental-bmc`:

- Without argv's exchange, optind, optarg and results only: 0.4 s, and 13.7 s. That
  version left argv in its order and gave a wrong SUCCESSFUL on
  getopt_dashdash_permute_fail, which main got right because its bodyless call
  overwrote argv.
- With the exchange on every call with argc > 2: 0.17 s, and 58 s.
- With the exchange only where glibc can exchange, as kept: 0.56 s, and 82.6 s.
  getopt_posix_safe and a "+" parse keep argv as it was.
- Also putting back the null argv[argc], an index the solver does not know: 4.2 s. It
  was dropped; after an exchange argv[argc] may be any of the pointers, as on main.
- Reading argv[i] for optarg costs most of the 9391 time: without the read 0.03 s,
  without the offset into the string 0.16 s (both before the exchange was added).

## Not modelled

- The exchange over-approximates: argv[1..argc] may hold any pointer into argv's object
  or the strings, not only a permutation, and the strings' contents become unknown, so
  a program reading them after the parse may get a bounds failure that glibc's
  permutation cannot give, as on main.
- Only the chosen longopts entry is read, not the scan up to it, so a longopts array
  without its null-name entry is not flagged (getopt_longopts_unterminated_fail is
  KNOWNBUG).
- glibc's `__nextchar`: a program that moves optind while glibc is inside a grouped
  "-abc" can get optind one past what it set, even argc + 1.
- The tie between a result and its optarg or optind step: the model may give 'b' with
  a null optarg though "b:" requires one, or -1 with a non-null one. A program that
  reads optarg for an option with a required argument then gets a NULL dereference
  under valid-memsafety, as it did on main.

## Tests

tests/vereda/getopt_*.c (13) and mem_external_optind_false.c. Each new C test also ran
natively under clang -fsanitize=address,undefined against glibc and agreed with its
expectation, except the freed-optstring and unterminated-longopts tests, which pass
natively because ASan does not check glibc's own reads. The tests of details only the
full model kept (the argument rule, 'W' with "W;", the RETURN_IN_ORDER result, optind
never going back, the permutation keeping every element) were dropped. getopt_long_contract_safe
parses with "+", so that its checks of argv and optarg do not meet the exchange's
over-approximation; getopt_dashdash_permute_fail checks that the exchange happens.

Follow-up issues: the getopt model's precision (exact permutation, optarg's argument rule, longopts read up to the entry, __nextchar, argv[argc]) is #1547; comm_3args_ok's cost at bound 5 is #1548.
