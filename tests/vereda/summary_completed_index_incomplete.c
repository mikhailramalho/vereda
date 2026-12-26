// RUN: -m32 --property unreach-call --unwind 4
// RUN: -m64 --property unreach-call --unwind 4
// EXPECT: ^  FAILED +\[main\.assertion\.\d+\]  line \d+  unwinding assertion loop \d+$
// EXPECT: ^VERIFICATION FAILED$
// A unit update elsewhere in the body cannot establish that the first
// child finishes. With an odd input it never reaches the limit.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 1023, i = 0;
  while (i <= n) {
    for (unsigned j = 0; j != n; j += 2)
      ;
    for (unsigned j = 0; j < 3; ++j)
      ++i;
    i -= 2;
  }
}
