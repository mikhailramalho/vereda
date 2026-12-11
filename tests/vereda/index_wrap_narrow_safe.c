// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_wrap_narrow_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct Big { char b[0x20000]; };
static struct Big g[2];
int main(void) {
  unsigned short i = __VERIFIER_nondet_uint() ? 1 : 0;
  __VERIFIER_assert(g[i].b[1] == 0);
}
