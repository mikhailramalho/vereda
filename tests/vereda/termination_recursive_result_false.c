// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
static unsigned descend(unsigned n) {
  if (n != 0)
    return descend(n - 1);
  return 1;
}
int main(void) {
  while (descend(20)) {}
  return 0;
}
