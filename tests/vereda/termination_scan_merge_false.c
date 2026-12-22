// From #1780
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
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
