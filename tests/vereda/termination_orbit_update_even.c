// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^FALSE_TERMINATION$
// A stride of half the modulus preserves the low bit on both updates.
int main(void) {
  unsigned x = 1, a = 1;
  while (x) {
    a += 1u << 31;
    x &= a;
  }
}
