// Stage encode: public CaDiCaL C interface subset used for clause proposals.
// The packaged library exports these ccadical.h functions without installing
// the header. CMake tests the complete subset before enabling the producer.
#pragma once

extern "C" {
struct CCaDiCaL;
CCaDiCaL *ccadical_init();
void ccadical_release(CCaDiCaL *);
void ccadical_add(CCaDiCaL *, int);
void ccadical_constrain(CCaDiCaL *, int);
void ccadical_assume(CCaDiCaL *, int);
int ccadical_solve(CCaDiCaL *);
int ccadical_val(CCaDiCaL *, int);
void ccadical_set_terminate(CCaDiCaL *, void *, int (*)(void *));
}
