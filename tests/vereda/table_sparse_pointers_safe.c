// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A few pointers in a large table of nulls, read at a symbolic index: every
// entry without a stored byte is the fill.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct op { int code; int arg; };
static struct op ops[3] = {{1, 10}, {2, 20}, {3, 30}};
static struct op *table[4096];
int main(void) {
  table[7] = &ops[0];
  table[1000] = &ops[1];
  table[4095] = &ops[2];
  for (int k = 0; k < 4; k++) {
    unsigned i = __VERIFIER_nondet_uint() % 4096;
    struct op *p = table[i];
    if (p && p->arg != p->code * 10)
      reach_error();
    if (p && i != 7 && i != 1000 && i != 4095)
      reach_error();
  }
}
