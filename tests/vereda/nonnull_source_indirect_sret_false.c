// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
struct S { long a, b, c; };
struct S use(int *p) __attribute__((nonnull(1)));
struct S use(int *p) { return (struct S){0, 0, 0}; }
int main(void) {
  struct S (*fp)(int *) = use;
  fp(0);
  return 0;
}
