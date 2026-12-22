// From #1780
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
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
