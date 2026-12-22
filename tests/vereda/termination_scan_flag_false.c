// From #1780
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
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

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
