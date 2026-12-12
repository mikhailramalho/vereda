// Exact-equivalence tests for bucketed differenceCandidates() against the
// reference pairwise algorithm, plus sparse-row pathEqualityCandidates() tests
// and scaling checks on wide loops.
#undef NDEBUG
#include "analysis/differences.h"
#include "analysis/path_equalities.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <cstdio>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace llvm;
using namespace vereda::analysis;

namespace {

// Exact reference implementation of the original pairwise differenceCandidates.
class RefBodyTerms {
  ScalarEvolution &se;
  DenseMap<Value *, const SCEV *> cache;

public:
  explicit RefBodyTerms(ScalarEvolution &se) : se(se) {}
  const SCEV *get(Value *value) {
    if (auto it = cache.find(value); it != cache.end())
      return it->second;
    if (isa<UndefValue, PoisonValue>(value))
      return nullptr;
    const SCEV *term = nullptr;
    if (auto *c = dyn_cast<ConstantInt>(value))
      term = se.getConstant(c);
    else if (auto *op = dyn_cast<BinaryOperator>(value)) {
      if (op->getOpcode() == Instruction::Add ||
          op->getOpcode() == Instruction::Sub) {
        const SCEV *a = get(op->getOperand(0)), *b = get(op->getOperand(1));
        if (!a || !b)
          return cache[value] = nullptr;
        term = op->getOpcode() == Instruction::Add ? se.getAddExpr(a, b)
                                                   : se.getMinusSCEV(a, b);
      }
    }
    if (!term)
      term = se.getUnknown(value);
    cache[value] = term;
    return term;
  }
};

bool refPreserved(Value *a, Value *b, const SCEV *difference,
                  ScalarEvolution &se, Loop &loop,
                  std::set<std::pair<Value *, Value *>> &active,
                  RefBodyTerms *body = nullptr) {
  const SCEV *ta = body ? body->get(a) : se.getSCEV(a);
  const SCEV *tb = body ? body->get(b) : se.getSCEV(b);
  if (ta && tb && se.getMinusSCEV(ta, tb) == difference)
    return true;
  if (!active.emplace(a, b).second)
    return false;
  bool result = false;
  auto *pa = dyn_cast<PHINode>(a);
  auto *pb = dyn_cast<PHINode>(b);
  if (pa && pb && pa->getParent() == pb->getParent() &&
      pa->getParent() != loop.getHeader() && loop.contains(pa)) {
    result = true;
    for (unsigned i = 0; i < pa->getNumIncomingValues(); ++i) {
      int j = pb->getBasicBlockIndex(pa->getIncomingBlock(i));
      if (j < 0 || !refPreserved(pa->getIncomingValue(i), pb->getIncomingValue(j),
                                 difference, se, loop, active, body)) {
        result = false;
        break;
      }
    }
  } else if (auto *sa = dyn_cast<SelectInst>(a)) {
    if (auto *sb = dyn_cast<SelectInst>(b))
      if (sa->getCondition() == sb->getCondition() &&
          (!body || !isa<UndefValue, PoisonValue>(sa->getCondition())))
        result = refPreserved(sa->getTrueValue(), sb->getTrueValue(), difference,
                              se, loop, active, body) &&
                 refPreserved(sa->getFalseValue(), sb->getFalseValue(),
                              difference, se, loop, active, body);
  }
  active.erase({a, b});
  return result;
}

std::vector<Candidate> refDifferenceCandidates(Function &f) {
  if (f.isDeclaration())
    return {};
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  std::vector<Candidate> out;
  for (Loop *loop : li.getLoopsInPreorder()) {
    BasicBlock *entry = loop->getLoopPreheader();
    if (!entry)
      continue;
    RefBodyTerms body(se);
    SmallVector<PHINode *> phis;
    for (PHINode &phi : loop->getHeader()->phis())
      if (phi.getType()->isIntegerTy())
        phis.push_back(&phi);
    auto propose = [&](PHINode *a, PHINode *b) {
      unsigned width = a->getType()->getIntegerBitWidth();
      APInt one(width, 1);
      Candidate c{loop->getHeader(), {}, {ConstantRange(APInt(width, 0))}};
      c.terms = {{a, one}, {b, -one},
                 {a->getIncomingValueForBlock(entry), -one},
                 {b->getIncomingValueForBlock(entry), one}};
      out.push_back(std::move(c));
    };
    SmallVector<std::optional<APInt>> steps;
    for (PHINode *phi : phis)
      steps.push_back(isa<Instruction, Argument, ConstantInt>(
                          phi->getIncomingValueForBlock(entry))
                          ? constantStep(*phi, *loop)
                          : std::nullopt);
    SmallVector<unsigned> parent(phis.size());
    std::iota(parent.begin(), parent.end(), 0);
    auto root = [&](unsigned i) {
      while (parent[i] != i)
        i = parent[i];
      return i;
    };
    for (unsigned i = 0; i < phis.size(); ++i) {
      for (unsigned j = i + 1; j < phis.size(); ++j) {
        PHINode *a = phis[i], *b = phis[j];
        if (a->getType() != b->getType())
          continue;
        const SCEV *difference = se.getMinusSCEV(se.getSCEV(a), se.getSCEV(b));
        bool holds = true;
        for (unsigned k = 0; k < a->getNumIncomingValues(); ++k) {
          BasicBlock *block = a->getIncomingBlock(k);
          if (!loop->contains(block))
            continue;
          std::set<std::pair<Value *, Value *>> active;
          if (!refPreserved(a->getIncomingValue(k),
                            b->getIncomingValueForBlock(block), difference, se,
                            *loop, active)) {
            holds = false;
            break;
          }
        }
        if (!holds)
          continue;
        bool sameStep = steps[i] && steps[j] && *steps[i] == *steps[j];
        if (!sameStep &&
            isa<Instruction, Argument, ConstantInt>(
                a->getIncomingValueForBlock(entry)) &&
            isa<Instruction, Argument, ConstantInt>(
                b->getIncomingValueForBlock(entry))) {
          sameStep = true;
          const SCEV *headerDifference =
              se.getMinusSCEV(se.getUnknown(a), se.getUnknown(b));
          for (unsigned k = 0; k < a->getNumIncomingValues(); ++k) {
            BasicBlock *block = a->getIncomingBlock(k);
            if (!loop->contains(block))
              continue;
            std::set<std::pair<Value *, Value *>> active;
            if (!refPreserved(a->getIncomingValue(k),
                              b->getIncomingValueForBlock(block),
                              headerDifference, se, *loop, active, &body)) {
              sameStep = false;
              break;
            }
          }
        }
        if (sameStep) {
          unsigned x = root(i), y = root(j);
          parent[std::max(x, y)] = std::min(x, y);
        } else
          propose(a, b);
      }
    }
    for (unsigned j = 0; j < phis.size(); ++j)
      if (unsigned i = root(j); i != j)
        propose(phis[i], phis[j]);
  }
  return out;
}

LLVMContext ctx;

std::unique_ptr<Module> parseIR(const std::string &ir) {
  SMDiagnostic diag;
  auto m = parseAssemblyString(ir, diag, ctx);
  if (!m) {
    diag.print("difference_buckets", errs());
    assert(false && "IR parse failed");
  }
  assert(!verifyModule(*m, &errs()));
  return m;
}

void checkExactMatch(const char *name, const std::string &ir) {
  auto m = parseIR(ir);
  Function *f = m->getFunction("main");
  assert(f);
  auto got = differenceCandidates(*f);
  auto want = refDifferenceCandidates(*f);
  if (got != want) {
    std::fprintf(stderr, "MISMATCH in %s: got %zu vs want %zu\n", name,
                 got.size(), want.size());
    for (const auto &c : got)
      std::fprintf(stderr, "  got:  %s\n", c.describe().c_str());
    for (const auto &c : want)
      std::fprintf(stderr, "  want: %s\n", c.describe().c_str());
    std::fprintf(stderr, "%s\n", ir.c_str());
    assert(false);
  }
}

void testMergePhisAndSelects() {
  // Reversed incoming block order on merge phis, nested selects, mixed widths,
  // i1 (where -1 == 1), collapsed select vs add, and undef starts.
  checkExactMatch("merge_select_mixed", R"(
declare i32 @nondet()
declare i1 @nondet1()

define i32 @main(i32 %s, i8 %s8) {
entry:
  br label %head
head:
  %a = phi i32 [ 0, %entry ], [ %am, %merge ]
  %b = phi i32 [ %s, %entry ], [ %bm, %merge ]
  %c = phi i32 [ undef, %entry ], [ %cm, %merge ]
  %d = phi i32 [ 5, %entry ], [ %dm, %merge ]
  %e = phi i32 [ 7, %entry ], [ %en, %merge ]
  %p1 = phi i1 [ false, %entry ], [ %p1n, %merge ]
  %q1 = phi i1 [ true, %entry ], [ %q1n, %merge ]
  %x8 = phi i8 [ 1, %entry ], [ %x8n, %merge ]
  %y8 = phi i8 [ %s8, %entry ], [ %y8n, %merge ]
  %cond = call i1 @nondet1()
  br i1 %cond, label %then, label %else
then:
  %step = call i32 @nondet()
  %a1 = add i32 %a, %step
  %b1 = add i32 %b, %step
  %c1 = add i32 %c, %step
  %d1 = add i32 %d, 1
  br label %merge
else:
  %a2 = sub i32 %a, 2
  %b2 = sub i32 %b, 2
  %c2 = sub i32 %c, 2
  %d2 = add i32 %d, 1
  br label %merge
merge:
  %am = phi i32 [ %a1, %then ], [ %a2, %else ]
  %bm = phi i32 [ %b2, %else ], [ %b1, %then ]
  %cm = phi i32 [ %c1, %then ], [ %c2, %else ]
  %dm = phi i32 [ %d1, %then ], [ %d2, %else ]
  %en = add i32 %e, 1
  %p1n = select i1 %cond, i1 %q1, i1 %p1
  %q1n = select i1 %cond, i1 %p1, i1 %q1
  %x8a = add i8 %x8, 3
  %x8b = add i8 %x8, -5
  %x8n = select i1 %cond, i8 %x8a, i8 %x8b
  %y8a = add i8 %y8, 3
  %y8b = add i8 %y8, -5
  %y8n = select i1 %cond, i8 %y8a, i8 %y8b
  %go = call i1 @nondet1()
  br i1 %go, label %head, label %exit
exit:
  ret i32 0
}
)");
}

void testCollapsedAndMinMaxSelects() {
  // Collapsed select(c, a+1, a+1) vs add, mixed constantStep vs BodyTerms
  // non-transitivity case, and smin/smax select inside a merge phi.
  checkExactMatch("collapsed_minmax_mixed_samestep", R"(
declare i32 @nondet()
declare i1 @nondet1()

define i32 @main(i32 %x) {
entry:
  br label %head
head:
  %i = phi i32 [ 0, %entry ], [ %in, %merge ]
  %j = phi i32 [ 1, %entry ], [ %jn, %merge ]
  %k = phi i32 [ 2, %entry ], [ %kn, %merge ]
  %m = phi i32 [ 3, %entry ], [ %mn, %merge ]
  %n = phi i32 [ 4, %entry ], [ %nn, %merge ]
  %c = call i1 @nondet1()
  br i1 %c, label %b1, label %b2
b1:
  %i1 = add i32 %i, 1
  %is = select i1 %c, i32 %i1, i32 %i1
  %k1 = add i32 %k, 1
  %k1x = add i32 %k1, %x
  %k1y = sub i32 %k1x, %x
  %ks = select i1 %c, i32 %k1y, i32 %k1y
  %lt = icmp slt i32 %x, 10
  %mn1 = select i1 %lt, i32 %x, i32 10
  %m1 = add i32 %m, %mn1
  %n1 = add i32 %n, %mn1
  br label %merge
b2:
  %i2 = add i32 %i, 1
  %k2 = add i32 %k, 1
  %k2x = add i32 %k2, %x
  %k2y = sub i32 %k2x, %x
  %m2 = add i32 %m, 2
  %n2 = add i32 %n, 2
  br label %merge
merge:
  %in = phi i32 [ %is, %b1 ], [ %i2, %b2 ]
  %kn = phi i32 [ %ks, %b1 ], [ %k2y, %b2 ]
  %mn = phi i32 [ %m1, %b1 ], [ %m2, %b2 ]
  %nn = phi i32 [ %n1, %b1 ], [ %n2, %b2 ]
  %jn = add i32 %j, 1
  %go = call i1 @nondet1()
  br i1 %go, label %head, label %exit
exit:
  ret i32 0
}
)");
}

void testNestedLoopsAndMultiBackedge() {
  // Nested loop with AddRec inner phis, LCSSA phis, and two outer backedges.
  checkExactMatch("nested_and_multi_backedge", R"(
declare i1 @nondet1()

define i32 @main(i32 %s) {
entry:
  br label %outer
outer:
  %a = phi i32 [ 0, %entry ], [ %a_lcssa, %latch1 ], [ %a_b2, %latch2 ]
  %b = phi i32 [ %s, %entry ], [ %b_lcssa, %latch1 ], [ %b_b2, %latch2 ]
  %c = phi i32 [ 5, %entry ], [ %c_add, %latch1 ], [ %c_b2, %latch2 ]
  %pick = call i1 @nondet1()
  br i1 %pick, label %inner_pre, label %latch2
inner_pre:
  br label %inner
inner:
  %ia = phi i32 [ %a, %inner_pre ], [ %ia1, %inner ]
  %ib = phi i32 [ %b, %inner_pre ], [ %ib1, %inner ]
  %ik = phi i32 [ 0, %inner_pre ], [ %ik1, %inner ]
  %ia1 = add i32 %ia, 1
  %ib1 = add i32 %ib, 1
  %ik1 = add i32 %ik, 1
  %stay = call i1 @nondet1()
  br i1 %stay, label %inner, label %latch1
latch1:
  %a_lcssa = phi i32 [ %ia, %inner ]
  %b_lcssa = phi i32 [ %ib, %inner ]
  %k_lcssa = phi i32 [ %ik, %inner ]
  %c_add = add i32 %c, %k_lcssa
  %go1 = call i1 @nondet1()
  br i1 %go1, label %outer, label %exit
latch2:
  %a_b2 = add i32 %a, 4
  %b_b2 = add i32 %b, 4
  %c_b2 = add i32 %c, 4
  %go2 = call i1 @nondet1()
  br i1 %go2, label %outer, label %exit
exit:
  ret i32 0
}
)");
}

// Each latch has its own merge. Modes mix structural recursion with SCEV
// simplification at depth zero; paired counters share steps but can use different
// representations. Other counters use independently generated steps.
std::string makeMultiLatch(std::mt19937 &rng, unsigned latches, bool regression,
                           unsigned selectLatch = 0) {
  unsigned n = regression ? 2 : 4 + rng() % 5;
  std::string ir = "define i32 @main(i32 %step, i32 %route, i1 %cond) {\nentry:\n"
                   "  br label %head\nhead:\n";
  for (unsigned i = 0; i < n; ++i) {
    ir += "  %x" + std::to_string(i) + " = phi i32 [ " +
          std::to_string(i) + ", %entry ]";
    for (unsigned l = 0; l < latches; ++l)
      ir += ", [ %v" + std::to_string(l) + "_" + std::to_string(i) +
            ", %m" + std::to_string(l) + " ]";
    ir += "\n";
  }
  ir += "  switch i32 %route, label %exit [\n";
  for (unsigned l = 0; l < latches; ++l)
    ir += "    i32 " + std::to_string(l) + ", label %d" + std::to_string(l) + "\n";
  ir += "  ]\n";
  for (unsigned l = 0; l < latches; ++l) {
    std::string tag = std::to_string(l);
    ir += "d" + tag + ":\n  br i1 %cond, label %t" + tag + ", label %f" + tag + "\n";
    std::vector<std::string> steps(n), other(n);
    std::vector<unsigned> modes(n);
    for (unsigned i = 0; i < n; ++i) {
      steps[i] = i == 1 ? steps[0] : (rng() % 2 ? "%step" : std::to_string(rng() % 7));
      other[i] = i == 1 ? other[0] : std::to_string(rng() % 7 + 1);
      modes[i] = rng() % 6;
      if (modes[i] == 4)
        other[i] = steps[i];
      if (regression) {
        steps[i] = "1";
        other[i] = l == selectLatch ? "5" : "2";
        modes[i] = l == selectLatch ? (i == 0 ? 1 : 0) : 3;
      }
    }
    for (const char *side : {"t", "f"}) {
      ir += std::string(side) + tag + ":\n";
      for (unsigned i = 0; i < n; ++i) {
        std::string id = tag + "_" + std::to_string(i);
        ir += "  %" + std::string(side) + id + " = add i32 %x" + std::to_string(i) +
              ", " + (side[0] == 't' ? steps[i] : other[i]) + "\n";
      }
      ir += "  br label %m" + tag + "\n";
    }
    ir += "m" + tag + ":\n";
    // Put all phis first, including the simplified merge-phi variants.
    for (unsigned i = 0; i < n; ++i) {
      std::string id = tag + "_" + std::to_string(i);
      if (modes[i] == 5)
        ir += "  %v" + id + " = phi i32 [ %f" + id + ", %f" + tag +
              " ], [ %t" + id + ", %t" + tag + " ]\n";
      else if (modes[i] >= 3)
        ir += "  %v" + id + " = phi i32 [ %t" + id + ", %t" + tag +
              " ], [ %f" + id + ", %f" + tag + " ]\n";
    }
    for (unsigned i = 0; i < n; ++i) {
      std::string id = tag + "_" + std::to_string(i);
      if (modes[i] < 3) {
        ir += "  %a" + id + " = add i32 %x" + std::to_string(i) + ", " + steps[i] + "\n";
        ir += "  %b" + id + " = add i32 %x" + std::to_string(i) + ", " + other[i] + "\n";
        if (modes[i] == 0)
          ir += "  %v" + id + " = add i32 %a" + id + ", 0\n";
        else
          ir += "  %v" + id + " = select i1 " + (modes[i] == 1 ? "true" : "%cond") +
                ", i32 %a" + id + ", i32 %b" + id + "\n";
      }
    }
    ir += "  br label %head\n";
  }
  return ir + "exit:\n  ret i32 0\n}\n";
}

void testMultiLatchMixedSignatures() {
  std::mt19937 rng(1570);
  for (unsigned latch = 0; latch < 2; ++latch) {
    auto ir = makeMultiLatch(rng, 2, true, latch);
    auto m = parseIR(ir);
    assert(refDifferenceCandidates(*m->getFunction("main")).size() == 1);
    checkExactMatch("two_latch_select_and_merge", ir);
  }
  for (unsigned i = 0; i < 400; ++i) {
    auto randomIR = makeMultiLatch(rng, 2 + rng() % 3, false);
    checkExactMatch(("random_multilatch_" + std::to_string(i)).c_str(), randomIR);
  }
}

void testWideLoopsExact() {
  auto makeWide = [](unsigned n, bool sameStep) {
    std::string ir = "declare i32 @nondet()\ndeclare i1 @nondet1()\n"
                     "define i32 @main() {\nentry:\n  br label %head\nhead:\n";
    for (unsigned i = 0; i < n; ++i)
      ir += "  %x" + std::to_string(i) + " = phi i32 [ " + std::to_string(i) +
            ", %entry ], [ %m" + std::to_string(i) + ", %merge ]\n";
    ir += "  %c = call i1 @nondet1()\n  br i1 %c, label %then, label %else\n"
          "then:\n  %s = call i32 @nondet()\n";
    for (unsigned i = 0; i < n; ++i)
      ir += "  %t" + std::to_string(i) + " = add i32 %x" + std::to_string(i) +
            (sameStep ? ", %s\n" : ", " + std::to_string(i + 1) + "\n");
    ir += "  br label %merge\nelse:\n";
    for (unsigned i = 0; i < n; ++i)
      ir += "  %f" + std::to_string(i) + " = add i32 %x" + std::to_string(i) +
            (sameStep ? ", 3\n" : ", " + std::to_string(2 * i + 5) + "\n");
    ir += "  br label %merge\nmerge:\n";
    for (unsigned i = 0; i < n; ++i)
      ir += "  %m" + std::to_string(i) + " = phi i32 [ %t" + std::to_string(i) +
            ", %then ], [ %f" + std::to_string(i) + ", %else ]\n";
    ir += "  %go = call i1 @nondet1()\n  br i1 %go, label %head, label %exit\n"
          "exit:\n  ret i32 0\n}\n";
    return ir;
  };
  // Exact match against pairwise oracle on 64 phis (both same and distinct).
  checkExactMatch("wide_64_same", makeWide(64, true));
  checkExactMatch("wide_64_distinct", makeWide(64, false));

  // Check candidate counts at 400 phis without a machine-dependent deadline.
  for (bool sameStep : {true, false}) {
    auto m = parseIR(makeWide(400, sameStep));
    auto cs = differenceCandidates(*m->getFunction("main"));
    assert(cs.size() == (sameStep ? 399u : 0u));
  }
}

void testSparsePathEqualities() {
  // Wrapping multiplication that zeroes a coefficient mod 2^8 (128 * 2 == 0),
  // subtraction cancellation, and 9 branches with 200 counters.
  auto mWrap = parseIR(R"(
declare i1 @nondet1()

define i32 @main() {
entry:
  br label %head
head:
  %a = phi i8 [ 0, %entry ], [ %an, %body ]
  %b = phi i8 [ 0, %entry ], [ %bn, %body ]
  %go = call i1 @nondet1()
  br i1 %go, label %body, label %exit
body:
  %c = call i1 @nondet1()
  %m1 = mul i8 %b, 128
  %m2 = mul i8 %m1, 2
  %a1 = add i8 %a, %m2
  %a2 = add i8 %a1, 1
  %b_cancel = sub i8 %a, %a
  %b1 = add i8 %b, %b_cancel
  %b2 = add i8 %b1, 2
  %an = select i1 %c, i8 %a2, i8 %a
  %bn = select i1 %c, i8 %b2, i8 %b
  br label %head
exit:
  ret i32 0
}
)");
  auto cs = pathEqualityCandidates(*mWrap->getFunction("main"));
  assert(cs.size() == 1);
  assert(cs[0].describe() == "2*%a + -1*%b in [0,1)");

  // Check sparse-row candidates for 200 counters and 9 selects (512 paths).
  unsigned n = 200, branches = 9;
  std::string ir = "declare i1 @nondet1()\ndefine i32 @main() {\nentry:\n"
                   "  br label %head\nhead:\n";
  for (unsigned i = 0; i < n; ++i)
    ir += "  %x" + std::to_string(i) + " = phi i32 [ " + std::to_string(i) +
          ", %entry ], [ %xn" + std::to_string(i) + ", %body ]\n";
  ir += "  %go = call i1 @nondet1()\n  br i1 %go, label %body, label %exit\nbody:\n";
  std::vector<std::string> cur(n);
  for (unsigned i = 0; i < n; ++i)
    cur[i] = "%x" + std::to_string(i);
  for (unsigned b = 0; b < branches; ++b) {
    ir += "  %c" + std::to_string(b) + " = call i1 @nondet1()\n";
    ir += "  %t" + std::to_string(b) + " = add i32 " + cur[b] + ", 1\n";
    ir += "  %f" + std::to_string(b) + " = add i32 " + cur[b] + ", 3\n";
    ir += "  %s" + std::to_string(b) + " = select i1 %c" + std::to_string(b) +
          ", i32 %t" + std::to_string(b) + ", i32 %f" + std::to_string(b) + "\n";
    cur[b] = "%s" + std::to_string(b);
  }
  for (unsigned i = 0; i < n; ++i)
    ir += "  %xn" + std::to_string(i) + " = add i32 " + cur[i] + ", " +
          std::to_string(i + 1) + "\n";
  ir += "  br label %head\nexit:\n  ret i32 0\n}\n";
  auto mWide = parseIR(ir);
  auto pe = pathEqualityCandidates(*mWide->getFunction("main"));
  assert(pe.size() == 4);
}

} // namespace

int main() {
  testMergePhisAndSelects();
  testCollapsedAndMinMaxSelects();
  testNestedLoopsAndMultiBackedge();
  testMultiLatchMixedSignatures();
  testWideLoopsExact();
  testSparsePathEqualities();
  return 0;
}
