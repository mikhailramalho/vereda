// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Stored through a pointer an outside function returned.
void reach_error(void);
int **slot(void);
int *get(void);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  int **s = slot();
  if (!s)
    return 0;
  *s = p;
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int **slot(void) { return &kept; }
int *get(void) { return kept; }
#endif
