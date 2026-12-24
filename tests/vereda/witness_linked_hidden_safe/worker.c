extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern unsigned s;
static void touch(void) {
  if (s != 0)
    ++s;
  if (s != 0)
    reach_error();
}
void seen(void) {
  while (__VERIFIER_nondet_uint())
    touch();
}
void hidden(void) {
  typedef int s;
  while (__VERIFIER_nondet_uint())
    touch();
}
