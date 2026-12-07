// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated
#include <stdatomic.h>
_Atomic int a[2];
int main(void) { _Atomic int *p = a; for (;;) atomic_fetch_add(p++, 1); }
