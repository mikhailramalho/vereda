// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// A heap block let out.
void reach_error(void);
void *malloc(unsigned long);
int opaque(int *);
int *get(void);
int main(void) {
  int *h = malloc(sizeof(int));
  if (!h)
    return 0;
  opaque(h);
  *h = 256;
  int *q = get();
  if (q)
    *q = 1;
  if (*h != 256)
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
