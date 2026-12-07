// RUN: -m32 --property=valid-memsafety --max-k-step=1
// RUN: -m64 --property=valid-memsafety --max-k-step=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Memory safety follows
static volatile unsigned char bytes[8];
int main(void) {
  bytes[8] = 1;
  return 0;
}
