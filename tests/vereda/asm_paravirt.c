// A paravirt call (3.x and 4.x arch_local_save_flags, arch_local_irq_restore
// and a PVOP_VCALL1) runs a function through pv_irq_ops or pv_mmu_ops,
// which the program only declares: a function it does not define, which may
// write memory outside the program but not a local whose address it does
// not get, and whose register outputs may hold anything.
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: call through a pointer to no function of the program
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

struct pv_irq_ops {
  void *save_fl, *restore_fl, *irq_disable, *irq_enable;
};
struct pv_mmu_ops {
  void *flush_tlb_user, *flush_tlb_kernel, *flush_tlb_single;
};
extern struct pv_irq_ops pv_irq_ops;
extern struct pv_mmu_ops pv_mmu_ops;

#define PARAVIRT_SITE(n)                                                                     \
  "771:\n\tcall *%c" #n ";\n772:\n.pushsection .parainstructions,\"a\"\n .balign 8 \n "   \
  ".quad  771b\n  .byte %c1\n  .byte 772b-771b\n  .short %c3\n.popsection\n"

static unsigned long arch_local_save_flags(void) {
  unsigned long f;
  __asm__ __volatile__(PARAVIRT_SITE(2)
                       : "=a"(f)
                       : "i"(46), "i"(&pv_irq_ops.save_fl), "i"(1)
                       : "memory", "cc");
  return f;
}

static void arch_local_irq_restore(unsigned long f) {
  unsigned long rax;
  __asm__ __volatile__(PARAVIRT_SITE(2)
                       : "=a"(rax)
                       : "i"(47), "i"(&pv_irq_ops.restore_fl), "i"(1), "D"(f)
                       : "memory", "cc");
}

static void flush_tlb_single(unsigned long addr) {
  unsigned long di, si, dx, cx, ax;
  __asm__ __volatile__(PARAVIRT_SITE(6)
                       : "=D"(di), "=S"(si), "=d"(dx), "=c"(cx), "=a"(ax)
                       : "i"(60), "i"(&pv_mmu_ops.flush_tlb_single), "i"(511), "D"(addr)
                       : "memory", "cc", "r8", "r9", "r10", "r11");
}

int main(void) {
  int x = __VERIFIER_nondet_int(), y = x;
  unsigned long flags = arch_local_save_flags();
  arch_local_irq_restore(flags);
  flush_tlb_single(flags);
  __VERIFIER_assert(x == y);
  return 0;
}
