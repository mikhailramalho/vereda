// Record fields reached by other address chains than s[i].field: a nested
// record, a constant element of an inner array, s->field and a moved pointer.
// The first record's count grows each time round, so the loop ends.
// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
struct count { short step; int done; };
struct item { unsigned char active; struct count count; int next[2]; };
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2 || n > 4)
    return 0;
  struct item s[n];
  for (int i = 0; i < n; ++i) {
    s[i].count.step = 1;
    s[i].count.done = 0;
    s[i].next[1] = (i + 1) % n;
  }
  s->active = 1;
  (s + 1)[n - 2].active = 0;
  int i = 0;
  while (s->count.done < 3) {
    i = s[i].next[1];
    (s + 1)[-1].active = !s[0].active;
    s[0].count.done += s[0].count.step;
  }
  return 0;
}
