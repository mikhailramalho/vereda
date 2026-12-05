// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix$
#include <assert.h>
extern int __vereda_unsupported_lock(void) __attribute__((const));
static volatile int sink;
int main(void) {
  int v = __vereda_unsupported_lock();
  sink = v;
  assert(sink == v);
  __asm__ volatile("lock; nop");
}
