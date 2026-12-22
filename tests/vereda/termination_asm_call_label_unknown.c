// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// The symbol an asm calls may be a label of another asm, even one in a
// function no call reaches, here a loop: refused (#1388).
void never_called(void) { __asm__ __volatile__(".globl spin\nspin: jmp spin"); }

int main(void) {
  __asm__ __volatile__("call spin" : : : "memory");
  return 0;
}
