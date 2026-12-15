extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern unsigned s;
static void count(void) {
  unsigned *alias = &s;
  while (__VERIFIER_nondet_uint()) {
    if (*alias != 0)
      ++*alias;
    if (s != 0)
      reach_error();
  }
}
void drive(void) { count(); }
