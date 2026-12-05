// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
static int a, b;
static int *slot = &a;
static void first(void) {}
static void second(void) {}
static void (*function_slot)(void) = first;
int main(void) {
  int *old = &b;
  __asm__ volatile("lock; xchg %0,%1" : "+r"(old), "+m"(slot) :: "memory");
  assert(old == &a && slot == &b);
  old = 0;
  __asm__ volatile("lock; xchg %0,%1" : "+r"(old), "+m"(slot) :: "memory");
  assert(old == &b && slot == 0);
  void (*function_old)(void) = second;
  __asm__ volatile("lock; xchg %0,%1"
                   : "+r"(function_old), "+m"(function_slot) :: "memory");
  assert(function_old == first && function_slot == second);
}
