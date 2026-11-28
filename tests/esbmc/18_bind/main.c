#include "bind.h"

int dn_expand(const u_char *msg, const u_char *eomorig,
              const u_char *comp_dn, char *exp_dn, int length)
{
  if (__VERIFIER_nondet_int())
    return -1;
  else {
    exp_dn[length-1] = (u_char) EOS;
  }
  return strlen(comp_dn);
}
// Imported from ESBMC regression/esbmc/18_bind
// RUN: --entry dn_expand --unwind 1 --no-unwinding-assertions
// EXPECT: ^VERIFICATION FAILED$
// Unwinding assertions off, so that the failure is the bug ESBMC finds: an invalid-pointer dereference (#29).
// MODE: FUTURE
// Vereda: verdict SUCCESSFUL
