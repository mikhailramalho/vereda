// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^UNKNOWN$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^TRUE$
// The hit path sets a nonzero flag that still permits another iteration.
int main(void) {
  int a[] = {1, 2, 3, 4};
  int found = 0;
  for (int i = 0; i < 4 && found != 2;) {
    if (a[i] == 3)
      found = 1;
    else
      ++i;
  }
  return 0;
}
