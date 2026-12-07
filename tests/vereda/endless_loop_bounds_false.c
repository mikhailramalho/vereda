// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated
int a[1];
int b[5];
volatile int s;
int main(void) {
 int *p = a;
 while (1) {
  if (p != a) { s += *p; p++; }
  else p = b;
 }
}
