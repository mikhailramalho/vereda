// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix at .*
static int a[100];
int main(void) {
  for (int i = 0; i < 100; ++i) {
    __asm__ volatile("lock; nop");
    a[i] = i;
  }
}
