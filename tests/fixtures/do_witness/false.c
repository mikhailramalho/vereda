// The false twin changes parity; an imported claim must not hide the error.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint() & ~1u;
  do {
    x += 3;
  } while (x < 20);
  if (x % 2u) reach_error();
  return 0;
}
