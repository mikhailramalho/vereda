// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion
volatile unsigned result;
int main(void) {
 for (;;) result = 42u / 2u;
}
