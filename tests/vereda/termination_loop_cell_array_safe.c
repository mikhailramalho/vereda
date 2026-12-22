// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
void drain(int *a, unsigned n) {
  for (unsigned i = 0; i < n; ++i)
    while (a[i] > 0)
      --a[i];
}
int main(void) {
  int a[3] = {7, 100, -2};
  drain(a, 3);
  return 0;
}
