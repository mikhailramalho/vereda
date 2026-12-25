// RUN: --property unreach-call -m64
// RUN: --property unreach-call -m32
// EXPECT: ^VERIFICATION FAILED$
// The subtraction across objects does not hide an error that does not
// depend on it.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char p[16], q[16];
  p[0] = q[0] = 1;
  volatile long d = q - p;
  if (__VERIFIER_nondet_int() == 7) reach_error();
  return 0;
}
