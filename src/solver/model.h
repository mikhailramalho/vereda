// Stage solver: the model's values of terms, for the counterexample and the
// witness.
#pragma once
#include "encode/terms.h"
#include <camada/camada.h>
#include <llvm/ADT/APInt.h>
#include <optional>
#include <algorithm>
#include <deque>
#include <llvm/ADT/DenseMap.h>

namespace vereda::solver {

// Reads each term's value once, and a constant the term builder folded from
// the builder, not the solver. A long trace is mostly a concrete loop, whose
// guards are few and whose values are constants, while Bitwuzla preprocesses
// the term again on every query: 100,000 iterations took seconds of queries.
class Model {
public:
  // The solver must hold the model while this is used.
  Model(camada::SMTSolver &s, encode::Terms &terms) : s(s), terms(terms) {}

  // e's value, width 1 for a Bool and the IEEE bits for a float, or null
  // when the model has none.
  const llvm::APInt *value(const encode::Term &e) {
    if (const llvm::APInt *c = terms.constant(e))
      return c;
    auto [it, fresh] = values.try_emplace(e.id(), nullptr);
    if (!fresh)
      return it->second;
    unsigned low;
    if (auto source = terms.modelSource(e, low)) {
      // Query the whole source once. Recursive insertion can grow the map.
      if (const auto *bits = value(source))
        return values[e.id()] = &storage.emplace_back(bits->extractBits(e.width(), low));
      return nullptr;
    }
    auto x = terms.solverTerm(e);
    if (x->isBoolSort()) {
      if (auto b = s.getBool(x))
        it->second = &storage.emplace_back(1, b.value());
    } else if (auto bits = x->isFPSort() ? s.getFPInBin(x) : s.getBVInBin(x)) {
      it->second = &storage.emplace_back(bits.value().size(), bits.value(), 2);
    }
    return it->second;
  }

  // Instantiate a summary step at the iteration reached by trace replay.
  // In particular, select(nondet_array, k) becomes select(nondet_array, i).
  encode::Term atIteration(const encode::Term &e, const encode::Term &index,
                           const llvm::APInt &iteration) {
    return terms.substitute(e, index, terms.bv(iteration));
  }

  // Snapshot the formula's reads of a summarized nondet call. Its template
  // read at index is not an observation of another concrete iteration.
  std::vector<encode::Term> replayReads(encode::Term call, encode::Term index) {
    encode::Term array, at;
    if (!terms.selected(call, array, at) || at != index)
      return {};
    auto reads = terms.readIndices(array);
    std::erase(reads, index);
    return reads;
  }

  // Records that e is known to be true in this model, avoiding a solver
  // evaluation of a large violated-check term during trace building.
  void assumeTrue(const encode::Term &e) {
    if (!terms.constant(e))
      values[e.id()] = &storage.emplace_back(1, 1);
  }

  // Whether the model reaches a step with this guard.
  bool reaches(const encode::Term &guard) {
    const llvm::APInt *v = value(guard);
    return v && v->isOne();
  }

private:
  camada::SMTSolver &s;
  encode::Terms &terms;
  // Callers retain value pointers across subsequent queries.
  std::deque<llvm::APInt> storage;
  llvm::DenseMap<const void *, const llvm::APInt *> values;
};

} // namespace vereda::solver
