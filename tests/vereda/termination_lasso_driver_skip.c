// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
// Only the dispatch arm reads the uninitialised argument.
extern int __VERIFIER_nondet_int(void);
extern void service(int *);
int main(void) {
  int *p;
  while (__VERIFIER_nondet_int())
    if (__VERIFIER_nondet_int() == 1)
      service(p);
}
