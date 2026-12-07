// Stage walker: checks scalar linear rankings on one loop transition.
#pragma once
#include "walker/walker.h"
#include <llvm/ADT/STLFunctionalExtras.h>
namespace vereda::walker {
// A conservative first client: a scalar entry with one non-nested loop and
// no defined callees. No entry invariant about a changing phi is assumed.
bool ranking(llvm::Function &entry, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             llvm::function_ref<bool(encode::Term)> unsatisfiable);
}
