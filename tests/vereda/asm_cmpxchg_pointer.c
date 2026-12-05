// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
#if __SIZEOF_POINTER__ == 8
#define CAS "lock; cmpxchgq %2,%1"
#else
#define CAS "lock; cmpxchgl %2,%1"
#endif
static int a = 11, b = 22, c = 33;
static volatile uintptr_t expected_bits;
static void *word_cas(void **p, void *expected, void *value) {
  void *old;
  __asm__ volatile(CAS : "=a"(old), "+m"(*(volatile unsigned long *)p)
                   : "r"(value), "0"(expected) : "memory");
  return old;
}
static void *ptr_cas(void **p, void *expected, void *value) {
  void *old;
  __asm__ volatile(CAS : "=a"(old), "+m"(*p)
                   : "r"(value), "0"(expected) : "memory");
  return old;
}
typedef int (*function)(void);
static int first(void) { return 11; }
static int second(void) { return 22; }
static function fn_cas(function *p, function expected, function value) {
  function old;
  __asm__ volatile(CAS : "=a"(old), "+m"(*(volatile unsigned long *)p)
                   : "r"(value), "0"(expected) : "memory");
  return old;
}
int main(void) {
  void *slot = &a;
  assert(word_cas(&slot, &a, &b) == &a);
  assert(slot == &b && *(int *)slot == 22);
  assert(word_cas(&slot, &a, &c) == &b);
  assert(slot == &b);
  assert(ptr_cas(&slot, &b, 0) == &b && slot == 0);
  assert(ptr_cas(&slot, 0, &a) == 0 && slot == &a);
  expected_bits = (uintptr_t)&a;
  assert(word_cas(&slot, (void *)expected_bits, &c) == &a && slot == &c);
  uintptr_t raw = (uintptr_t)&a;
  assert(word_cas((void **)&raw, &a, &b) == &a);
  assert(raw == (uintptr_t)&b && *(int *)(void *)raw == 22);
  raw = UINTPTR_MAX;
  assert((uintptr_t)word_cas((void **)&raw, 0, &a) == UINTPTR_MAX);
  assert(raw == UINTPTR_MAX);
  function fn = first;
  function old = fn_cas(&fn, first, second);
  assert(old == first && fn == second && old() == 11 && fn() == 22);
  assert(fn_cas(&fn, first, 0) == second && fn == second);
}
