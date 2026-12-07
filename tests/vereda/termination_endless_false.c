// RUN: --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The walk ends other properties' paths at an endless loop. Under
// termination a reachable repeated header state proves an infinite run.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  if (__VERIFIER_nondet_int())
    while (1)
      ;
  return 0;
}
