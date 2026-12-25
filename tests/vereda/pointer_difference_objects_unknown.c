// RUN: --property unreach-call -m64
// RUN: --property unreach-call -m32
// EXPECT: ^VERIFICATION UNKNOWN: subtraction of pointers that may be into different objects$
// p - q is undefined (C17 6.5.6p9). Compiled natively the arrays are
// adjacent and the error is reached, so SUCCESSFUL would be wrong.
extern void reach_error(void);
int main(void) {
  char p[16], q[16];
  p[0] = q[0] = 1;
  if (q - p == 16 || p - q == 16) reach_error();
  return 0;
}
