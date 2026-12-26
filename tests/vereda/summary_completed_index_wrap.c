// RUN: -m32 --property unreach-call --unwind 4
// RUN: -m64 --property unreach-call --unwind 4
// EXPECT: ^  FAILED +\[main\.assertion\.\d+\]  line \d+  unwinding assertion loop \d+$
// EXPECT: ^VERIFICATION FAILED$
// An inclusive maximum can wrap even after proving the unit update.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), i = 0;
  while (i <= n) {
    for (unsigned j = 0; j < 3; ++j)
      ++i;
    i -= 2;
  }
}
