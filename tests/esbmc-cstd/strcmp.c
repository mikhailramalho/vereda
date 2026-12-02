#include <string.h>

int main ()
{
  char key[] = "apple";
  char buffer[10];
  do {
     scanf ("%79s",buffer);
  } while (strcmp (key,buffer) != 0);

  assert(!strcmp (key,buffer));

  return 0;
}
// Imported from ESBMC regression/cstd/strcmp
// RUN: --max-k-step 15
// EXPECT-NOT: ^VERIFICATION FAILED$
// Vereda: unmet EXPECT-NOT: ^VERIFICATION FAILED$
// Vereda: ESBMC does not check where scanf writes; %79s may store 80 bytes into buffer's 10 (#718)
// MODE: KNOWNBUG
// Vereda: verdict FAILED
// Its imported verdict needed ESBMC's bound, and Vereda does not settle it without one within the test timeout: a no-false-alarm test.
// Capped at bound 15 so it does not spend the test timeout climbing incremental BMC's bounds.
