// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// The paravirt interrupt operations save or clear the calling thread's own
// flag: no SC event, so the mutex alone orders count.
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
struct paravirt_callee_save { void *func; };
struct pv_irq_ops {
  struct paravirt_callee_save save_fl, restore_fl, irq_disable, irq_enable;
  void (*safe_halt)(void);
};
extern struct pv_irq_ops pv_irq_ops;
#define PVOP(slot)                                                          \
  __asm__ volatile ("771:\n\tcall *%c2;\n772:\n.pushsection .parainstructions,\"a\"\n" \
                    " .balign 8 \n .quad  771b\n  .byte %c1\n  .byte 772b-771b\n"     \
                    "  .short %c3\n.popsection\n"                                     \
                    : "=a" (eax) : "i" (44UL), "i" (&pv_irq_ops.slot), "i" (1)        \
                    : "memory", "cc")
static unsigned long save_flags(void) {
  unsigned long eax;
  PVOP(save_fl.func);
  return eax;
}
static void irq_disable(void) {
  unsigned long eax;
  PVOP(irq_disable.func);
}
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static int count;
static void *worker(void *arg) {
  unsigned long flags = save_flags();
  irq_disable();
  pthread_mutex_lock(&m);
  count++;
  pthread_mutex_unlock(&m);
  return (void *)flags;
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
