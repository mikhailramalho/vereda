// From #1780
// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
