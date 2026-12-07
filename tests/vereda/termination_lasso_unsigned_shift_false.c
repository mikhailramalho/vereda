// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
int main(void) {
  unsigned long x = 1;
  while (x != 0)
    x = (x & 1UL) ? x << (sizeof(x) * 8 - 1) : x >> (sizeof(x) * 8 - 1);
  return 0;
}
