// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// PointsTo confines the indirect write to a; the volatile saved slot itself
// remains unchanged, so the inner loop is unreachable after the write.
extern unsigned __VERIFIER_nondet_uint(void);
static int *volatile saved;
int main(void) {
 int a=7; saved=&a;
 unsigned n=__VERIFIER_nondet_uint();
 for(unsigned i=0;i<n;++i) { *saved=0; while(a) { } }
 return 0;
}
