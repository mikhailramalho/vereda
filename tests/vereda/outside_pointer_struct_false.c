// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Passed inside a struct, two pointers deep.
void reach_error(void);
struct in { int *p; };
struct out { int n; struct in *in; };
int opaque(struct out *);
int *get(void);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  struct in in = {p};
  struct out o = {1, &in};
  opaque(&o);
  if (secret != 256)
    return 0;
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int opaque(struct out *o) {
  kept = o->in->p;
  return 0;
}
int *get(void) { return kept; }
#endif
