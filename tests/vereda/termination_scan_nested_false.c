// From #1780
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// A reset after a match can repeat the same inner scan forever.
int main(void) {
  char text[] = "abaac";
  char *p = text;
  do {
    do {
      if (!*p++)
        return 0;
    } while (p[-1] != 'a');
    if (*p == 'b')
      p = text;
  } while (*p != 'c');
  return 0;
}

// Vereda: unmet EXPECT: ^FALSE_TERMINATION$
// MODE: FUTURE
// Vereda: verdict FAILED
