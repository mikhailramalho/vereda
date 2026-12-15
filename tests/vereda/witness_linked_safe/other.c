extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s = 7;
extern unsigned s;
static void count(void);
void count(void) {
  while (__VERIFIER_nondet_uint()) {
    if (s != 7)
      ++s;
    if (s != 7)
      reach_error();
  }
}
void other(void) { count(); }
