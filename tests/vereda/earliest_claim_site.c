// peek's claim is made first (at peek(y), safe as y is 0), so it is solved
// first; the run that violates it reads b[1] in get(x) before, and that
// per-site claim of get is the one reported (#1391).
// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/valid-memsafety.prp --unwind 2
// RUN: --property-file %S/properties/valid-memsafety.prp --incremental-solver
// EXPECT: ^FALSE_DEREF$
// EXPECT: Violated property:\n  file \S+ line 16 column 38 function get\n
// EXPECT: ^  FAILED       \[get\.array-bounds-violated\.1\]  line 16  dereference failure: array bounds violated$
// EXPECT-NOT: \[peek\.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int a[1], b[1];
volatile int sink;
static void peek(unsigned i) { sink = a[i]; }
static void get(unsigned i) { sink = b[i]; }
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x < 2 && y < 2 && y * y == 0);
  peek(y);
  get(y);
  get(x);
  peek(x);
  return 0;
}
