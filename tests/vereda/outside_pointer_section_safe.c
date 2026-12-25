// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The table built by the linker holds another address only.
void reach_error(void);
static int secret = 256;
static int *p = &secret;
static int other;
static int *const entry __attribute__((used, section("tab"))) = &other;
extern int *const __start_tab[];
int main(void) {
  if (p != &secret)
    return 0;
  int *q = __start_tab[0];
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}
