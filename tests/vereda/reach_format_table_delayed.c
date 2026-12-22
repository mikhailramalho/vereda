// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);

static struct row {
  int tag;
  const char *fmt;
} rows[] = {{1, "%d"}, {1, "%d"}, {0, 0}};

int main(void) {
  char buf[16];
  for (struct row *r = rows; r->tag; ++r) {
    sprintf(buf, r->fmt, 7);
    if (buf[0] == 55 && r != rows) reach_error();
  }
}
