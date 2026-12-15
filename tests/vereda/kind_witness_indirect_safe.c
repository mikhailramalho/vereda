// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_indirect_safe.yml
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --invariant-witness %S/kind_witness_indirect_safe.yml
// EXPECT: Imported 1 witness candidate
// EXPECT: ^VERIFICATION SUCCESSFUL$

void reach_error(void) { __builtin_trap(); }
unsigned cells[2];
unsigned *p;
void update(void) { *p = *p * 3u + 8u; }
int main(void) {
  p = cells;
  for (unsigned i = 0; i < 100; ++i) {
    if (i % 5 == 2 && (*p & 7u)) reach_error();
    update();
  }
  return 0;
}
