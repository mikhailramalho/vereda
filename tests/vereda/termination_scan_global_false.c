// From #1780
// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^TRUE$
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
