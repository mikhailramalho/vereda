// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
void drain(unsigned *a, unsigned i, unsigned j) {
  while (a[i] > 0) {
    --a[i];
    a[j] = 100;
  }
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(a, 1, 1);
  return 0;
}
