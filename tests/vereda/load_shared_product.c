// RUN: --incremental-bmc --k-induction -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// property() reads r on a path that knows flag. r is a choice on a * v < b,
// and v a choice on flag: the comparison the facts do not settle stays the
// one the path's guard holds, instead of a second product over the side of v
// that flag picks, which the solver had to prove equal to the first (#1382).
extern unsigned long __VERIFIER_nondet_ulong(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern short __VERIFIER_nondet_short(void);
extern void abort(void);
extern void __assert_fail(const char *, const char *, unsigned int, const char *)
    __attribute__((__nothrow__, __leaf__)) __attribute__((__noreturn__));
void reach_error(void) { __assert_fail("0", "load_shared_product.c", 11, "reach_error"); }
void __VERIFIER_assert(int cond) {
  if (!cond) {
    reach_error();
    abort();
  }
}
void assume_abort_if_not(int cond) {
  if (!cond)
    abort();
}

unsigned long a = 3, b = 16, v = 1;
unsigned char pick = 0, flag = 0;
short r = -256, x = 4, y = 32;

void step(void) {
  if (pick) {
    if (flag)
      v = b;
    else
      v = 0;
  }
  if (a * v < b) {
    r = x;
  } else if (y >= 32) {
    if (flag)
      r = 100;
    else
      r = y;
  }
}

int property(void) {
  return (pick ? (flag ? v == b : v == 0) : 1) && (a * v < b ? r == x : (y >= 32 ? (flag ? r == 100 : r == y) : 1));
}

int main(void) {
  while (1) {
    a = __VERIFIER_nondet_ulong();
    b = __VERIFIER_nondet_ulong();
    pick = __VERIFIER_nondet_uchar();
    flag = __VERIFIER_nondet_uchar();
    assume_abort_if_not(flag <= 1);
    x = __VERIFIER_nondet_short();
    y = __VERIFIER_nondet_short();
    step();
    __VERIFIER_assert(property());
  }
  return 0;
}
