// A paravirt call runs a function the program does not define, which may
// write the memory outside the program, a global the program declares
// without defining included, and gives any flags.
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

struct pv_irq_ops {
  void *save_fl, *restore_fl, *irq_disable, *irq_enable;
};
extern struct pv_irq_ops pv_irq_ops;
extern unsigned long jiffies;

static void arch_local_irq_disable(void) {
  unsigned long rax;
  __asm__ __volatile__("771:\n\tcall *%c2;\n772:\n.pushsection .parainstructions,\"a\"\n "
                       ".balign 8 \n .quad  771b\n  .byte %c1\n  .byte 772b-771b\n  .short "
                       "%c3\n.popsection\n"
                       : "=a"(rax)
                       : "i"(48), "i"(&pv_irq_ops.irq_disable), "i"(1)
                       : "memory", "cc");
}

int main(void) {
  jiffies = 5;
  arch_local_irq_disable();
  __VERIFIER_assert(jiffies == 5);
  return 0;
}
