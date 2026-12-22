// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
unsigned drain(unsigned *p) {
  unsigned *steps = __builtin_alloca(sizeof(unsigned));
  *steps = 0;
  while (*p > 0) {
    *p = 100;
    ++*steps;
  }
  return *steps;
}
int main(void) {
  unsigned a[2] = {7, 100};
  unsigned n = drain(&a[1]);
  while (n > 0)
    --n;
  return 0;
}
