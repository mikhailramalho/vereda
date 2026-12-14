// Stage walker: construct a lexicographic rank for a bit-vector relation.
#pragma once
#include "encode/terms.h"
#include <llvm/ADT/STLFunctionalExtras.h>

namespace vereda::walker {
using RankQuery = llvm::function_ref<bool(encode::Term, llvm::ArrayRef<encode::Term>,
                                          std::vector<llvm::APInt> &)>;

// Each column is a finite, repeatable observation at both ends of a
// transition. Query returns true only for UNSAT, otherwise a refuting
// valuation in watch order, or an empty vector on failure.
bool synthesise(encode::Terms &t, encode::Term next,
                llvm::ArrayRef<encode::Term> pre, llvm::ArrayRef<encode::Term> post,
                RankQuery query, bool checkStutterFirst = false);
}
