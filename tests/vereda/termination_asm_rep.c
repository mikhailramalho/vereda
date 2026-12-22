// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^SCEV bounds every loop and no function recurses$
// A repeated string instruction ends once its count register is zero. One
// that stores passes because the asm says it writes memory (#1388).
int main(void) {
  char buf[16] = {1, 2, 3};
  unsigned long sum = 0;
  for (int i = 0; i < 8; i++) {
    const char *from = buf;
    char *to = buf;
    unsigned long n = sizeof buf, m = sizeof buf;
    unsigned char last;
    __asm__ __volatile__("rep; lodsb" : "+S"(from), "+c"(n), "=a"(last));
    __asm__ __volatile__("rep stosb" : "+D"(to), "+c"(m) : "a"(i) : "memory");
    sum += last;
  }
  return sum == 0;
}
