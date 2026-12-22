b, c;
main()
{
  long *a = malloc(b);
  a[c] = a[c];
  if (a[c])
  d:
    reach_error();
}
// Imported from ESBMC regression/parallel-solving/array_tiling
// RUN: --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// MODE: FUTURE
// EXPECT: ^Bug found \(k = 1\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \A(?![\s\S]*Unable to prove or falsify the program)[\s\S]*\Z
// Vereda: verdict none
