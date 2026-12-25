// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT-NOT: ^FALSE_TERMINATION$
// An unset _Bool gets an arbitrary byte, which the range [0,2) on its load
// does not cover: the load is not admitted and no repeated state is claimed.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  _Bool stop;
  unsigned n = 0;
  while (n < 5u)
    if (stop)
      n = n + 1u;
  return 0;
}
