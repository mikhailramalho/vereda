// RUN: -m64 --unwind 5 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m32 --unwind 5 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: --incremental-bmc --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

__attribute__((noinline)) static unsigned char *recurse(int n) {
  unsigned char x;
  if (n) return recurse(n - 1);
  return &x;
}
int main(void) {
  unsigned char *p = 0;
  for (int i = 0; i < 2; ++i) p = recurse(2);
  return *(volatile unsigned char *)p;
}
