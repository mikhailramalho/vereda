// RUN: -m32 --unwind 6 --termination --prune-const-writes
// RUN: -m64 --unwind 6 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// All three signed operations execute without overflow on the cycle.
int main(void) {
  int x = 1;
  while (1) {
    x = x * -1;
    x = x + 2;
    x = x - 2;
  }
}
