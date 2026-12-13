// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 --explicit-state-search=false
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 --explicit-state-search=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: retrying with header candidates in dispatch
// EXPECT: Proved by k-induction
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int reader_pc, runnable;

void dispatch(void) {
  while (runnable) {
    if (__VERIFIER_nondet_int()) {
      if (reader_pc == 2)
        reach_error();
      reader_pc = 1;
      runnable = 0;
    }
  }
}

int main(void) {
  do {
    runnable = 1;
    dispatch();
  } while (__VERIFIER_nondet_int());
  return 0;
}
