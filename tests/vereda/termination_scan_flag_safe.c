// From #1780
// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The hit path leaves i unchanged but sets the exit flag.
int main(void) {
  int a[] = {1, 2, 3, 4};
  int found = 0;
  for (int i = 0; i < 4 && !found;) {
    if (a[i] == 3)
      found = 1;
    else
      ++i;
  }
  return 0;
}
