// RUN: --property unreach-call --k-induction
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
