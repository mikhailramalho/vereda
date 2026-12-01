// Juliet's printLine: printf("%s\n", line), which clang makes puts(line),
// of a buffer freed before; the read fails at printLine's call to it.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[printLine\.invalidated-dynamic-object\.1\]  line 12  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>

static void printLine(const char *line) {
  if (line != NULL)
    printf("%s\n", line);
}

int main(void) {
  char *data = malloc(8);
  if (!data)
    return 0;
  data[0] = 'A';
  data[1] = 0;
  free(data);
  printLine(data);
  return 0;
}
