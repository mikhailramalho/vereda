// Addresses of array elements inside nested aggregates of a global table:
// stripping the promises of those constant expressions rebuilds each
// aggregate holding one, and only those.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
int a[8]; struct in { int *p; int k; }; struct out { struct in i[2]; int *q; long d; };
struct out t[3] = {{{{&a[1], 1}, {&a[2], 2}}, &a[3], (long)&a[5] + 4}, {{{0, 3}, {&a[7], 4}}, a, 7}, {{{0, 0}, {0, 0}}, 0, 0}};
int *v[2] = {&a[4], &a[6]};
int main(void){ *t[0].i[1].p = 5; *v[1] = 2; assert(a[2] == 5 && t[1].i[1].p == &a[7] && a[6] == 2 && t[0].d == (long)&a[6]); return 0; }
