void main(a, argv) int a;
char **argv;
{
  for (;;)
    if (argv[1])
      break;
}
// Imported from ESBMC regression/esbmc/github_2377_2
// RUN: --solver z3
// EXPECT-NOT: ^VERIFICATION FAILED$
// Its imported failure was only ESBMC's bound, and neither tool settles it without one: a no-false-alarm and performance test.
