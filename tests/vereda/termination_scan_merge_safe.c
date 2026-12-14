// From #1780
// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The return arm carries an unchanged pointer to a shared cleanup block.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  while (*p) {
    char *q = p;
    if (*q == 'z')
      return 1;
    p++;
  }
  return 0;
}

// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
