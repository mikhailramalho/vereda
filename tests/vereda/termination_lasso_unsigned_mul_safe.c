// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) {
  unsigned long x = 4;
  while (x != 0) x = (x * 3UL) & 3UL;
  return 0;
}
