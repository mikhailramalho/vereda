// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// A local let out.
void reach_error(void);
int opaque(int *);
int *get(void);
int main(void) {
  int local;
  opaque(&local);
  local = 256;
  int *q = get();
  if (q)
    *q = 1;
  if (local != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int opaque(int *s) {
  kept = s;
  return 0;
}
int *get(void) { return kept; }
#endif
