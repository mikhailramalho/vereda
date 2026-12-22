// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Code an asm puts in .text runs where the asm stands: this jump never
// ends (#1444).
int main(void) {
  __asm__ __volatile__(".pushsection .text\n1: jmp 1b\n.popsection");
  return 0;
}
