// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// A volatile slot retains the existing unsupported summary fallback.
extern unsigned __VERIFIER_nondet_uint(void);
static int *volatile saved;
int main(void) {
 int a=7; saved=&a;
 unsigned n=__VERIFIER_nondet_uint();
 for(unsigned i=0;i<n;++i) { *saved=0; while(a) { } }
 return 0;
}
