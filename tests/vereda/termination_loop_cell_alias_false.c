// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: repeated loop-header state
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
void drain(unsigned *p, unsigned *q) {
  while (*p > 0) {
    --*p;
    *q = 100;
  }
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(&a[1], &a[1]);
  return 0;
}
