// RUN: -m32 --property=valid-memsafety --max-k-step=1
// RUN: -m64 --property=valid-memsafety --max-k-step=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Memory safety follows
static volatile unsigned char bytes[8];
static void step(void) { bytes[8] = 1; }
int main(void) { step(); return 0; }
