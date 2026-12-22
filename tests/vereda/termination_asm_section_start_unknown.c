// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// The linker points __start_spin at section spin, where an asm put a jump
// to itself (#1388).
void never(void) { __asm__ __volatile__(".pushsection spin,\"ax\"\n.byte 0xeb,0xfe\n.popsection"); }
int main(void) {
  __asm__ __volatile__("call __start_spin" : : : "memory");
  return 0;
}
