float a;

void my_memset(char* ptr, int byte, int N)
{
  for(int i = 0; i < N; i++)
	  ptr[i] = byte;
}

main() {
  for (;;) {
    my_memset(&a, 0, sizeof(a));
    reach_error();
    for (;;)
      ;
  }
}
// Imported from ESBMC regression/esbmc/github_1508_non_optimized
// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// MODE: FUTURE
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict none
