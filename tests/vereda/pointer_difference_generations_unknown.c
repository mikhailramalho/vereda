// RUN: --property unreach-call -m64
// RUN: --property unreach-call -m32
// EXPECT: ^VERIFICATION UNKNOWN: subtraction of pointers that may be into different objects$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// One allocation site, but a block of its own each time round.
extern void reach_error(void);
extern void *malloc(__SIZE_TYPE__);
int main(void) {
  char *old = 0;
  for (int i = 0; i < 3; i++) {
    char *p = malloc(16);
    if (!p) return 0;
    if (old && p - old == 5) reach_error();
    old = p;
  }
  return 0;
}
