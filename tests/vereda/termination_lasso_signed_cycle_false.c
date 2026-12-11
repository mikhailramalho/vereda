// RUN: -m32 --property termination --unwind 6
// RUN: -m64 --property termination --unwind 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// All three signed operations execute without overflow on the cycle.
int main(void) {
  int x = 1;
  while (1) {
    x = x * -1;
    x = x + 2;
    x = x - 2;
  }
}
