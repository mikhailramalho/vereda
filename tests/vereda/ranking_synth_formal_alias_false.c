// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The two addresses have different SSA definitions but the same storage.
void drain(unsigned *p, unsigned *q) {
  while (*p > 1) {
    --*p;
    *q = 100;
  }
}
int main(void) {
  unsigned a = 100;
  drain(&a, &a);
  return 0;
}
