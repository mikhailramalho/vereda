// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned int __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a = 11, b = 17;
int main(void) {
  int *tab[2] = {&a, &b};
  // Writing this integer byte back preserves the pointer representation,
  // but its provenance differs from the pointer bytes preceding it.
  unsigned char saved = ((unsigned char *)&tab[1])[sizeof(int *) - 1];
  ((volatile unsigned char *)&tab[1])[sizeof(int *) - 1] = saved;
  // Check both the known-byte and array-backed pointer-load paths.
  (void)*(int *volatile *)&tab[__VERIFIER_nondet_uint() % 2u];
  // Rejecting the known-byte fold flushes the table; read its arrays next.
  int v = *tab[__VERIFIER_nondet_uint() % 2u];
  if (v != 11 && v != 17) reach_error();
  return 0;
}
