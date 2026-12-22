// From #1780
// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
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
