// RUN: -m32 --property termination --unwind 6
// RUN: -m64 --property termination --unwind 6
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Modulo arithmetic gives a two-state cycle, but its first add is UB.
int main(void) {
  int x = 0;
  while (1)
    x = x + (-2147483647 - 1);
}
