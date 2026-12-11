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
// RUN: --k-induction --property unreach-call
// MODE: FUTURE
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict none
