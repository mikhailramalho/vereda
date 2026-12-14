// From #1780
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// The unchanged pointer reaches a backedge on a match.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  while (*p) {
    char *q = p;
    if (*q == 'd')
      continue;
    p++;
  }
  return 0;
}

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
