// RUN: --property termination -m64
// RUN: --property termination -m32
// EXPECT: ^VERIFICATION UNKNOWN: subtraction of pointers that may be into different objects$
// The loop runs forever where the two arrays are adjacent.
int main(void) {
  char p[16], q[16];
  p[0] = q[0] = 1;
  while (q - p == 16 || p - q == 16)
    ;
  return 0;
}
