// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// alternative_input/io, two replacements, section/previous and nested metadata.
int main(void) {
  int x = 1, out;
  __asm__ volatile("661: nop\n662:\n.skip -((((6651f-6641f) ^ (((6651f-6641f) ^ (6652f-6642f)) & -(-((6651f-6641f) - (6652f-6642f))))) - (662b-661b)) > 0) * (((6651f-6641f) ^ (((6651f-6641f) ^ (6652f-6642f)) & -(-((6651f-6641f) - (6652f-6642f))))) - (662b-661b)),0x90\n663:\n"
    ".pushsection .altinstructions,\"a\"\n.long 661b-.\n.long 6641f-.\n"
    ".word 0\n.byte 663b-661b\n.byte 6651f-6641f\n.byte 663b-662b\n"
    ".long 661b-.\n.long 6642f-.\n.word 1\n.byte 663b-661b\n"
    ".byte 6652f-6642f\n.byte 663b-662b\n.popsection\n"
    ".pushsection .altinstr_replacement,\"ax\"\n6641: nop\n6651:\n"
    ".pushsection .altinstructions,\"a\"\n.long 6641b-.\n.popsection\n"
    "6642: pause\n6652:\n.popsection" : "=r"(out) : "r"(x));
  __asm__ volatile("661: nop\n662:\n.section .altinstructions,\"a\"\n"
    ".balign 8\n.quad 661b\n.quad 663f\n.word 0\n.byte 662b-661b\n"
    ".byte 664f-663f\n.previous\n.section .discard,\"aw\",@progbits\n"
    ".byte 0xff+(664f-663f)-(662b-661b)\n.previous\n"
    ".section .altinstr_replacement,\"ax\"\n663: nop\n664:\n.previous");
  __asm__ volatile("661: prefetcht0 (%0)\n662:\n"
    ".pushsection .altinstructions,\"a\"\n.long 661b-.\n.long 6631f-.\n"
    ".word 0\n.byte 662b-661b\n.byte 6641f-6631f\n.popsection\n"
    ".pushsection .discard,\"aw\",@progbits\n"
    ".byte 0xff+(6641f-6631f)-(662b-661b)\n.popsection\n"
    ".pushsection .altinstr_replacement,\"ax\"\n"
    "6631: prefetchw (%0)\n6641:\n.popsection" : : "r"(&x));
  __asm__ volatile(".pushsection .altinstr_aux,\"ax\"\n1: nop\n2:\n.popsection");
  return 0;
}
