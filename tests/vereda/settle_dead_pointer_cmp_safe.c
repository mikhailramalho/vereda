// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of settle_dead_pointer_cmp_false.c.
extern int __VERIFIER_nondet_int(void);
int *p;
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 0 && x < 10) {
    int y = x + 1;
    if (y > 100 && p == 0)
      return 1;
  }
  return 0;
}
