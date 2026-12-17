// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*constant index outside array bounds
// The byte offset wraps to zero, leaving the bare global as the address.
unsigned g[4];
int main(void) {
  g[1UL << (sizeof(long) * 8 - 2)] = 1;
}
