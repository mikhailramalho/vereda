// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) {
  unsigned long x = 2;
  while (x != 0)
    x = (x & 1UL) ? x << (sizeof(x) * 8 - 1) : x >> (sizeof(x) * 8 - 1);
  return 0;
}
