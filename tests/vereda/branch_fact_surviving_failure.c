// RUN: -m32 --k-induction --incremental-bmc
// RUN: -m64 --k-induction --incremental-bmc
// EXPECT: Branch fact learning time: .*\(0 proposed\)
// EXPECT: ^VERIFICATION FAILED$
// An even counter is a true invariant once the first phase ends, but it
// cannot eliminate the later reachable failure on the other input.
int __VERIFIER_nondet_int(void);
void reach_error(void);

int main(void) {
  unsigned x = 0;
  int bad = __VERIFIER_nondet_int();
  while (__VERIFIER_nondet_int()) {
    if (x < 4)
      x++;
    else
      x += 2;
    if ((x > 4 && x % 2) || (bad && x == 8))
      reach_error();
  }
}
