// RUN: -m32 --property termination --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The program's own void read(void) has a C library name but not the
// library's type, so LLVM does not answer calls to it by name and its body
// is walked: turn cycles 1, 2, 1 and never reaches 5.
extern int __VERIFIER_nondet_int(void);
int turn;
void read(void) { turn = turn == 2 ? 1 : turn + 1; }
int main(void) {
  turn = __VERIFIER_nondet_int() & 1;
  while (turn != 5)
    read();
  return 0;
}
