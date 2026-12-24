// Interval refutation over boxes against the solver: a refuted claim must be
// unsatisfiable, on random terms over every operation the boxes evaluate, in
// all rounding modes. A reached one is a proposal and nearly always satisfiable.
#undef NDEBUG
#include "solver/float_boxes.h"
#include "solver/solver.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using camada::CheckResult;
using camada::FPEncoding;
using camada::SMTExprRef;
using vereda::solver::BoxResult;

int main(int argc, char **argv) {
  unsigned seed = argc > 1 ? atoi(argv[1]) : 1, rounds = argc > 2 ? atoi(argv[2]) : 100;
  std::mt19937 rng(seed);
  auto pick = [&](size_t n) { return size_t(rng() % n); };
  unsigned answers[5] = {}, wrongProposals = 0;
  for (unsigned round = 0; round < rounds; ++round) {
    auto created = vereda::solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto &s = **created;
    const auto native = FPEncoding::Native;
    auto half = s.mkFPSort(5, 10, native), single = s.mkFPSort(8, 23, native);
    std::vector<SMTExprRef> h, f, b, p; // half, single, 16 bits, Boolean
    h.push_back(s.mkSymbol("x", half));
    h.push_back(s.mkSymbol("y", half));
    b.push_back(s.mkSymbol("i", s.mkBVSort(16)));
    p.push_back(s.mkSymbol("c", s.mkBoolSort()));
    auto table = s.mkArrayConst(s.mkBVSort(4), s.mkBVFromDec(7, 16));
    for (int i = 0; i < 9; ++i)
      table = s.mkArrayStore(table, s.mkBVFromDec(rng() % 16, 4), s.mkBVFromDec(rng() & 0x7fff, 16));
    auto word = [&] {
      static const unsigned special[] = {0, 0x8000, 0x7c00, 0xfc00, 0x7e00, 1, 0x8001,
                                         0x3c00, 0xbc00, 0x7bff, 0x400, 0x3ff, 0xffff};
      unsigned v = pick(3) ? special[pick(std::size(special))] : rng() & 0xffff;
      std::string text;
      for (int i = 15; i >= 0; --i) text += v >> i & 1 ? '1' : '0';
      return text;
    };
    for (int i = 0; i < 2; ++i) {
      h.push_back(s.mkFPFromBin(word(), 5, native));
      b.push_back(s.mkBVFromBin(word(), 16));
    }
    auto rm = [&] {
      static const camada::RM modes[] = {camada::RM::ROUND_TO_EVEN, camada::RM::ROUND_TO_EVEN,
                                         camada::RM::ROUND_TO_AWAY, camada::RM::ROUND_TO_PLUS_INF,
                                         camada::RM::ROUND_TO_MINUS_INF, camada::RM::ROUND_TO_ZERO};
      return s.mkRM(modes[pick(std::size(modes))], native);
    };
    auto any = [&](std::vector<SMTExprRef> &v) { return v[pick(v.size())]; };
    auto grow = [&](std::vector<SMTExprRef> &v) {
      auto x = any(v), y = any(v);
      switch (pick(9)) {
      case 0: v.push_back(s.mkFPAdd(x, y, rm())); break;
      case 1: v.push_back(s.mkFPSub(x, y, rm())); break;
      case 2: v.push_back(s.mkFPMul(x, y, rm())); break;
      case 3: v.push_back(s.mkFPDiv(x, y, rm())); break;
      case 4: v.push_back(s.mkFPNeg(x)); break;
      case 5: v.push_back(s.mkFPAbs(x)); break;
      case 6: v.push_back(s.mkFPToIntegral(x, rm())); break;
      case 7: v.push_back(s.mkFPFMA(x, y, any(v), rm())); break;
      case 8: v.push_back(s.mkIte(any(p), x, y)); break;
      }
    };
    auto test = [&](std::vector<SMTExprRef> &v) {
      auto x = any(v), y = any(v);
      switch (pick(9)) {
      case 0: p.push_back(s.mkFPLt(x, y)); break;
      case 1: p.push_back(s.mkFPLe(x, y)); break;
      case 2: p.push_back(s.mkFPEqual(x, y)); break;
      case 3: p.push_back(s.mkEqual(x, y)); break;
      case 4: p.push_back(s.mkFPIsNaN(x)); break;
      case 5: p.push_back(s.mkFPIsInfinite(x)); break;
      case 6: p.push_back(s.mkFPIsZero(x)); break;
      case 7: p.push_back(s.mkFPIsNormal(x)); break;
      case 8: p.push_back(s.mkFPIsSubnormal(x)); break;
      }
    };
    f.push_back(s.mkFPToFP(any(h), single, rm()));
    for (int step = 0; step < 16; ++step) {
      switch (pick(12)) {
      case 0: case 1: case 2: grow(h); break;
      case 3: grow(f); break;
      case 4: test(h); break;
      case 5: test(f); break;
      case 6: f.push_back(s.mkFPToFP(any(h), single, rm())); break;
      case 7: h.push_back(s.mkFPToFP(any(f), half, rm())); break;
      case 8: f.push_back(s.mkFPSqrt(any(f), s.mkRM(camada::RM::ROUND_TO_EVEN, native))); break;
      case 9: {
        auto x = any(b), y = any(b);
        switch (pick(16)) {
        case 0: b.push_back(s.mkBVAdd(x, y)); break;
        case 1: b.push_back(s.mkBVSub(x, y)); break;
        case 2: b.push_back(s.mkBVMul(x, y)); break;
        case 3: b.push_back(s.mkBVAnd(x, y)); break;
        case 4: b.push_back(s.mkBVOr(x, y)); break;
        case 5: b.push_back(s.mkBVXor(x, y)); break;
        case 6: b.push_back(s.mkBVShl(x, y)); break;
        case 7: b.push_back(s.mkBVLshr(x, y)); break;
        case 8: b.push_back(s.mkBVAshr(x, y)); break;
        case 9: b.push_back(s.mkBVUDiv(x, y)); break;
        case 10: b.push_back(s.mkBVURem(x, y)); break;
        case 11: b.push_back(s.mkBVConcat(s.mkBVExtract(11, 4, x), s.mkBVExtract(7, 0, y))); break;
        case 12: b.push_back(s.mkBVSignExt(s.mkBVExtract(9, 2, x), 8)); break;
        case 13: b.push_back(s.mkBVZeroExt(s.mkBVExtract(15, 8, x), 8)); break;
        case 14: b.push_back(s.mkIte(any(p), s.mkBVNot(x), s.mkBVNeg(y))); break;
        case 15: b.push_back(s.mkArraySelect(table, s.mkBVExtract(3, 0, x))); break;
        }
        break;
      }
      case 10:
        switch (pick(6)) {
        case 0: h.push_back(s.mkBVToIEEEFP(any(b), half)); break;
        case 1: b.push_back(s.mkIEEEFPToBV(any(h))); break;
        case 2: h.push_back(s.mkSBVToFP(any(b), half, rm())); break;
        case 3: f.push_back(s.mkUBVToFP(any(b), single, rm())); break;
        case 4: b.push_back(s.mkFPToSBV(any(h), 16)); break;
        case 5: b.push_back(s.mkFPToUBV(any(f), 16)); break;
        }
        break;
      case 11: {
        auto x = any(b), y = any(b), q = any(p), r = any(p);
        switch (pick(8)) {
        case 0: p.push_back(s.mkBVUlt(x, y)); break;
        case 1: p.push_back(s.mkBVSle(x, y)); break;
        case 2: p.push_back(s.mkBVSlt(x, y)); break;
        case 3: p.push_back(s.mkEqual(x, y)); break;
        case 4: p.push_back(s.mkOr(q, r)); break;
        case 5: p.push_back(s.mkXor(q, r)); break;
        case 6: p.push_back(s.mkNot(q)); break;
        case 7: p.push_back(s.mkImplies(q, r)); break;
        }
        break;
      }
      }
    }
    for (int query = 0; query < 4; ++query) {
      test(pick(2) ? h : f);
      auto claim = p.back();
      if (pick(2)) claim = s.mkNot(claim);
      if (pick(2)) claim = s.mkAnd(claim, any(p));
      if (pick(3) == 0) claim = s.mkAnd(claim, s.mkNot(any(p)));
      auto r = vereda::solver::refuteByBoxes(s, claim, 200000);
      ++answers[r.kind];
      if (r.kind != BoxResult::Refuted && r.kind != BoxResult::Reached)
        continue;
      auto real = s.checkSatAssuming({claim});
      if (r.kind == BoxResult::Reached) {
        wrongProposals += real != CheckResult::SAT;
      } else if (real != CheckResult::UNSAT) {
        std::string text;
        claim->dump(text);
        std::printf("seed %u round %u: refuted, but the solver finds a model\n%s\n", seed, round,
                    text.c_str());
        return 1;
      }
    }
  }
  std::printf("refuted %u, reached %u, opaque %u, budget %u, no arithmetic %u\n", answers[0],
              answers[1], answers[2], answers[3], answers[4]);
  // The comparison means little unless both answers occur often.
  return answers[0] > rounds / 10 && answers[1] > rounds / 10 &&
                 wrongProposals * 50 < answers[1]
             ? 0 : 1;
}
