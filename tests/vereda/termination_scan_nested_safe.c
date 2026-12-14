// From #1780
// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The outer loop carries the inner scan's final pointer.
int main(void) {
  char text[] = "abaac";
  char *p = text;
  do {
    do {
      if (!*p++)
        return 0;
    } while (p[-1] != 'a');
  } while (*p != 'c');
  return 0;
}

// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
