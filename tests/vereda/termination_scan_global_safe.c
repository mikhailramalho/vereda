// From #1780
// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The global target gives the recurrent-state checker a matching control.
int target = 2;
int main(void) {
  int found = 0;
  for (int i = 0; i < 4 && !found;) {
    if (i == target)
      found = 1;
    else
      ++i;
    target &= 3;
  }
  return 0;
}
