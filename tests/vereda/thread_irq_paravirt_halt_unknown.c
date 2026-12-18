// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Only pv_irq_ops' four flag slots are known to touch no shared state;
// safe_halt, past them, is still refused in a threaded program.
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
static void *worker(void *arg) {
  unsigned long eax;
  PVOP(safe_halt);
  return arg;
}
int main(void) {
  pthread_t a;
  pthread_create(&a, 0, worker, 0);
  pthread_join(a, 0);
  return 0;
}
