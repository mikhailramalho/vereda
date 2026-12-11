// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Unselected fixup and alternative code and exception metadata do not
// transfer control into the program. rdtsc only supplies register outputs.
int main(void) {
  unsigned lo, hi;
  __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
  __asm__ volatile("1: nop\n2:\n"
                   ".pushsection __ex_table,\"a\"\n.balign 8\n.quad 1b,3f\n.popsection\n"
                   ".pushsection .fixup,\"ax\"\n3: jmp 2b\n.popsection");
  __asm__ volatile("661: nop\n662:\n"
                   ".pushsection .altinstructions,\"a\"\n"
                   ".long 661b - .\n.long 663f - .\n.word 0\n"
                   ".byte 662b-661b\n.byte 664f-663f\n.popsection\n"
                   ".pushsection .altinstr_replacement,\"ax\"\n"
                   "663: nop\n664:\n.popsection");
  return 0;
}
