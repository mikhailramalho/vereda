// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: unwinding assertion loop 0
// Going past an asm that calls outside the program proves nothing about the
// loop around it, which never ends (#1388).
int main(void) {
  char buf[8];
  unsigned x = 1;
  for (;;) {
    int err;
    unsigned long val;
    __asm__ __volatile__("call __get_user_1" : "=a"(err), "=d"(val) : "0"(buf));
    if (x == 0)
      break;
  }
  return 0;
}
