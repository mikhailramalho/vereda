// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The two addresses have different SSA definitions but the same storage.
static unsigned counter = 100;
__attribute__((noinline)) unsigned *address(void) {
  return &counter;
}
int main(void) {
  unsigned *p = address(), *q = address();
  while (*p > 1) {
    --*p;
    *q = 100;
  }
  return 0;
}
