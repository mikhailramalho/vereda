// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// A repeated store writes memory. The walker keeps memory across an asm that
// does not say it writes memory, as the kernel's insl does not, so the bound
// the store changes would stay 0 in a walk: refused (#1388).
int main(void) {
  unsigned char bound[4] = {0};
  unsigned char *to = bound;
  unsigned long n = sizeof bound;
  __asm__ __volatile__("rep; stosb" : "+D"(to), "+c"(n) : "a"(1));
  for (unsigned char i = 1; i != bound[0]; i += 2)
    ;
  return 0;
}
