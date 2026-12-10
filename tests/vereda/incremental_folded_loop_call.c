// A loop whose body calls a defined function, and whose exit depends on a
// nondet value, is still cut at each bound as before: only an exit
// test that folds lets the loop run past the bound (#1325).
// RUN: --property-file %S/properties/unreach-call.prp -m32
// RUN: --property-file %S/properties/unreach-call.prp -m64
// EXPECT: Checking bound k = 3$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int step(int i) { return i + 1; }
int main(void) {
  int n = __VERIFIER_nondet_int(), i;
  if (n < 0 || n > 100)
    return 0;
  for (i = 0; i < n; i = step(i))
    ;
  if (i == 3)
    reach_error();
  return 0;
}
