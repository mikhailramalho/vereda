// A paravirt call's register output, the flags save_fl returns, may hold
// anything.
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

struct pv_irq_ops {
  void *save_fl, *restore_fl, *irq_disable, *irq_enable;
};
extern struct pv_irq_ops pv_irq_ops;

int main(void) {
  unsigned long f;
  __asm__ __volatile__("771:\n\tcall *%c2;\n772:\n.pushsection .parainstructions,\"a\"\n "
                       ".balign 8 \n .quad  771b\n  .byte %c1\n  .byte 772b-771b\n  .short "
                       "%c3\n.popsection\n"
                       : "=a"(f)
                       : "i"(46), "i"(&pv_irq_ops.save_fl), "i"(1)
                       : "memory", "cc");
  __VERIFIER_assert(f == 0);
  return 0;
}
