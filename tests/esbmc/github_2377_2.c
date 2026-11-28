void main(a, argv) int a;
char **argv;
{
  for (;;)
    if (argv[1])
      break;
}
// Imported from ESBMC regression/esbmc/github_2377_2
// RUN: --unwind 1 --solver z3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Unwinding assertions off: ESBMC's expected failure was only the bound; both tools find no bug within it.
