// From #1780
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The hit path leaves i unchanged and fails to set the exit flag.
int target = 2;
int main(void) {
  int found = 0;
  for (int i = 0; i < 4 && !found;) {
    if (i == target)
      found = target == 4;
    else
      ++i;
    target &= 3;
  }
  return 0;
}
