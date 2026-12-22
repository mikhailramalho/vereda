// From #1780
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// After one step the short circuit skips every remaining access.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  unsigned n = 4;
  while (!n || *p++)
    n = 0;
  return 0;
}

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
