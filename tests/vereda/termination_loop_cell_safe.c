// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
void drain(unsigned *p) {
  while (*p > 0)
    --*p;
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(&a[1]);
  return 0;
}
