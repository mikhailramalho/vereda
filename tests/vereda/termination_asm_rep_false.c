// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: unwinding assertion loop 0
// Going past a repeated string instruction proves nothing about the loop
// around it, which never ends (#1388).
int main(void) {
  char buf[16] = {1, 2, 3};
  unsigned x = 1;
  for (;;) {
    const char *from = buf;
    unsigned long n = sizeof buf;
    unsigned char last;
    __asm__ __volatile__("rep; lodsb" : "+S"(from), "+c"(n), "=a"(last));
    if (x == 0)
      break;
  }
  return 0;
}
