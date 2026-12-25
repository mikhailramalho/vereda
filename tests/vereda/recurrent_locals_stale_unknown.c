// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// Every turn starts a new struct, read before it is written from the second
// turn on. LLVM would fold the undefined read to the first turn's value.
struct state { int go, other; };
int main(void) {
  int first = 1, go = 1;
  while (go) {
    struct state s;
    if (first)
      s.go = 1;
    first = 0;
    go = s.go;
  }
  return 0;
}
