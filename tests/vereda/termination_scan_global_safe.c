// From #1780
// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
