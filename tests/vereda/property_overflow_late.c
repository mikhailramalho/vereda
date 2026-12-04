// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: No overflow check is left
// A check reached only after the loop keeps the walk: no bound below the
// trip count holds it, so a check-free bound is no proof (#870).
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = __VERIFIER_nondet_int();
  for (unsigned i = 0; i < 4; i++)
    if (i == 3)
      x = x + 1;
  return x * 2;
}
