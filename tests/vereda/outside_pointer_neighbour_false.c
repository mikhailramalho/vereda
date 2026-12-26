// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// The outside code knows only other, but one past it may be where secret starts.
void reach_error(void);
int opaque(int *);
int *get(void);
static int other = 1, secret = 256;
static int *ends[2] = {&other, &secret};
int main(void) {
  int *o = ends[0], *p = ends[1];
  if (o != &other || p != &secret)
    return 0;
  opaque(o);
  if (o + 1 == p && get() == p)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int opaque(int *s) {
  kept = s + 1;
  return 0;
}
int *get(void) { return kept; }
#endif
