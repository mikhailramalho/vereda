// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// The asm passes spin to atexit by name in its text, where no IR use shows
// the address taken; exit then runs spin, which never ends (#1388). ir
// refuses an asm that names a function of the program before the proof's
// own check on the call to atexit would (#1444).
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
