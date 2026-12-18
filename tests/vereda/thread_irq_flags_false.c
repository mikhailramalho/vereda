// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// Masking interrupts on one CPU does not stop another pthread: cli does not
// make the unlocked increments atomic, so one can be lost.
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static unsigned long save_flags(void) {
  unsigned long flags;
  __asm__ volatile ("pushf ; pop %0" : "=rm" (flags) : : "memory");
  return flags;
}
static void restore_flags(unsigned long flags) {
  __asm__ volatile ("push %0 ; popf" : : "g" (flags) : "memory", "cc");
}
static void irq_disable(void) { __asm__ volatile ("cli" : : : "memory"); }
static void irq_enable(void) { __asm__ volatile ("sti" : : : "memory"); }
static int count;
static void *worker(void *arg) {
  unsigned long flags = save_flags();
  irq_disable();
  count++;
  irq_enable();
  restore_flags(flags);
  return arg;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  if (count != 2) reach_error();
  return 0;
}
