// RUN: -m32 --unwind 6 --termination --prune-const-writes
// RUN: -m64 --unwind 6 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Modulo arithmetic gives a two-state cycle, but its first add is UB.
int main(void) {
  int x = 0;
  while (1)
    x = x + (-2147483647 - 1);
}
