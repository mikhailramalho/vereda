// RUN: -m64 --property termination
// EXPECT: ^VERIFICATION UNKNOWN: call to atexit from inline assembly
// The asm passes spin to atexit by name in its text, where no IR use shows
// the address taken; exit then runs spin, which never ends (#1388).
void spin(void) {
  for (;;)
    ;
}
int main(void) {
  __asm__ __volatile__("mov spin@GOTPCREL(%%rip), %%rdi\n\tcall atexit"
                       :
                       :
                       : "memory", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11");
  return 0;
}
