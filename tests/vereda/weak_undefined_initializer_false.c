// A pointer initialised with the address of an undefined weak symbol may be
// null.
// RUN: --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int w __attribute__((weak));
static const struct {
  int n;
  int *p;
} table[2] = {{1, 0}, {2, &w}};
int main(void) {
  for (int i = 0; i < 2; i++)
    if (table[i].n == 2 && !table[i].p)
      reach_error();
  return 0;
}
