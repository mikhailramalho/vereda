// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Integer stores force integer provenance, including an address computed
// outside the loop. Fresh data must still include that exposed address.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned find(const int *a) {
 unsigned j=0; while(a[j]) ++j; return j;
}
#include <stdint.h>
int main(void) {
 uintptr_t *a=calloc(4,sizeof(uintptr_t));if(!a)return 0;
 int target=0;uintptr_t address=(uintptr_t)&target;unsigned n=__VERIFIER_nondet_uint();
 for(unsigned i=0;i<n&&i<16;++i)a[i&3]=i==9?address:0;
 while((int*)a[1]==&target);return 0;
}
