// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
__attribute__((noinline, const)) int __vereda_unsupported_lock(void) { return 7; }
int main(void) { assert(__vereda_unsupported_lock() == 7); }
