// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The twin of termination_lasso_own_read_false that always ends: the body
// of the program's read sets turn to 5 after at most three calls, a side
// effect no model of a library read has.
extern int __VERIFIER_nondet_int(void);
int turn;
void read(void) { turn = turn == 2 ? 5 : turn + 1; }
int main(void) {
  turn = __VERIFIER_nondet_int() & 1;
  while (turn != 5)
    read();
  return 0;
}
