// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^SCEV bounds every loop and no function recurses$
// An inline asm that calls the kernel's __get_user_N calls a routine the
// program does not define, which returns or blocks and calls nothing of the
// program, even one whose address is taken (#1388).
static int spin(void) {
  for (;;)
    ;
}

int (*handler)(void) = spin;

int main(void) {
  char buf[8];
  unsigned long sum = 0;
  for (int i = 0; i < 8; i++) {
    int err;
    unsigned long val;
    __asm__ __volatile__("call __get_user_1" : "=a"(err), "=d"(val) : "0"(buf + i));
    sum += val + err;
  }
  return sum == 0;
}
