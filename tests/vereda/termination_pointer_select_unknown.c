// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// A later write through the second select arm can make the following loop
// endless. Havocking only one observed arm loses that path.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned find(const int *a) {
 unsigned j=0; while(a[j]) ++j; return j;
}
int main(void) {
 int *a=calloc(4,sizeof(int)),*b=calloc(4,sizeof(int));if(!a||!b)return 0;
 unsigned n=__VERIFIER_nondet_uint();
 for(unsigned i=0;i<n&&i<16;++i)(i&1?b:a)[i&3]=i==9;
 while(b[1]);return 0;
}
