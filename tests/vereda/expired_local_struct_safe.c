// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block through a pointer kept in a field of another local.
struct box {
  int tag;
  int *p;
};
static int get(struct box *b) { return *b->p; }
int main(void) {
  struct box b = {0, 0};
  int r;
  {
    int l = 1;
    b.p = &l;
    r = get(&b) - 1;
  }
  return r;
}
