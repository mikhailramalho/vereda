// RUN: -m32 --property termination --unwind 6
// RUN: -m64 --property termination --unwind 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Unsigned wrapping is defined; each operation crosses its unsigned bound.
int main(void) {
  unsigned x = 0;
  while (1) {
    x = x - 1;
    x = x * 2;
    x = x + 2;
  }
}
