// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Small integers and pointers in one table: the integers share one decoding,
// the pointers keep their object.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static int cells[4] = {5, 6, 7, 8};
static int *table[256];
int main(void) {
  for (unsigned i = 0; i < 256; i++)
    table[i] = i % 8 == 0 ? (int *)(unsigned long)(i + 8) : &cells[i % 4];
  for (int k = 0; k < 4; k++) {
    unsigned i = __VERIFIER_nondet_uint() % 256;
    int *p = table[i];
    if (i % 8 == 0) {
      if ((unsigned long)p != i + 8)
        reach_error();
    } else if (*p != 5 + i % 4 + (i == 77))
      reach_error();
  }
}
