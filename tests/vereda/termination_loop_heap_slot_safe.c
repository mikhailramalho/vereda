// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^TRUE$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The global pointer slot stays unchanged; its private heap target is written.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
// This helper terminates, but its non-affine recurrence is not SCEV-counted.
static unsigned finish(unsigned k) {
 while(k) k=(k&1)?k-1:k/2;
 return k;
}
int *slot;
// A second scalar destination prevents the single-store array summary.
int other;
// A second function uses each global, so entry-global promotion cannot erase it.
static void save(int *p) { slot=p; }
static void note(unsigned x) { other=(int)(x&127); }
int main(void) {
 int *a=malloc(sizeof(int)); if(!a) return 0; *a=0;
 save(a);
 unsigned n=__VERIFIER_nondet_uint(),s=0;
 for(unsigned i=0;i<n;++i) { *slot=(i==9); note(i); s+=finish(2); }
 *slot=0;
 while(*a) { }
 free(a); return (int)(s&127);
}
