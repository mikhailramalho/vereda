// RUN: -m64 --property-file %S/properties/no-overflow.prp
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The function an inline asm calls overflows. ir keeps it, with its check,
// though only the asm's text names it (#1400).
int big = 2147483647;
void grow(void) { big = big + 1; }

int main(void) {
  __asm__ __volatile__("sub $128, %%rsp\ncall grow\nadd $128, %%rsp" : : :
                       "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc");
  return 0;
}
