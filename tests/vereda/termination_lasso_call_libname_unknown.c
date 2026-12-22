// RUN: --termination --prune-const-writes
// EXPECT-NOT: FAILED CHECK: non-termination
// The program's own toascii counts up, so the loop ends after 300 turns, but
// InstCombine reads a call to that name as x & 127, under which the loop
// would repeat its state: a callee with a C library name is not admitted.
int toascii(int c) { return (int)((unsigned)c + 1u); }

int main(void) {
  int x = 0;
  while (x != 300)
    x = toascii(x);
  return 0;
}
