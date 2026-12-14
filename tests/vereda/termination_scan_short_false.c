// From #1780
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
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
