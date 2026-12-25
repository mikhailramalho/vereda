// Weighted ranks are reconstructed wide; original updates remain modular.
#undef NDEBUG
#include "walker/ranking.h"
#include "walker/synthesis.h"
#include "solver/solver.h"
#include "solver/model.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Dominators.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <string>
#include <iostream>
#include <utility>
#include <vector>

using namespace vereda;
using namespace llvm;

struct Shape {
  bool subtract = false, reverse = false, duplicate = false, signedGuard = false;
  bool recognized = true, cycle = false;
  unsigned descent = 1;
};

static bool provesRank(unsigned width, unsigned coefficient, bool unchanged, bool bounds,
                       Shape shape = {}, unsigned *queries = nullptr) {
  LLVMContext context;
  std::string text = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()
define void @f(iWIDTH %x0, iWIDTH %y0) {
entry:
  br label %loop
loop:
  %x = phi iWIDTH [%x0, %entry], [%nx, %join]
  %y = phi iWIDTH [%y0, %entry], [%ny, %join]
  %xb = icmp ult iWIDTH %x, BOUND
  br i1 %xb, label %checky, label %exit
checky:
  %yb = icmp ult iWIDTH %y, BOUND
  br i1 %yb, label %checkrank, label %exit
checkrank:
  %scaled = mul iWIDTH %x, COEFFICIENT
  %sum = add iWIDTH %scaled, %y
  %more = icmp ugt iWIDTH %sum, 5
  br i1 %more, label %body, label %exit
body:
  %n = call i32 @__VERIFIER_nondet_int()
  %choose = icmp eq i32 %n, 0
  br i1 %choose, label %a, label %b
a:
  %ax = sub iWIDTH %x, 1
  %ay = add iWIDTH %y, UP
  br label %join
b:
  %bx = add iWIDTH %x, DX
  %by = sub iWIDTH %y, DOWN
  br label %join
join:
  %nx = phi iWIDTH [%ax, %a], [%bx, %b]
  %ny = phi iWIDTH [%ay, %a], [%by, %b]
  br label %loop
exit:
  ret void
})";
  auto replace = [&](const std::string &from, const std::string &to) {
    size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
      text.replace(pos, from.size(), to);
      pos += to.size();
    }
  };
  if (shape.duplicate) {
    replace("br i1 %more, label %body, label %exit",
            "br i1 %more, label %duplicate, label %exit");
    replace("body:\n", R"(duplicate:
  %scaled2 = mul iWIDTH %x, COEFFICIENT
  %sum2 = add iWIDTH %scaled2, %y
  %more2 = icmp ugt iWIDTH %sum2, 5
  br i1 %more2, label %body, label %exit
body:
)");
  }
  if (shape.subtract) {
    replace("%sum = add iWIDTH %scaled, %y", shape.reverse
              ? "%sum = sub iWIDTH %y, %scaled" : "%sum = sub iWIDTH %scaled, %y");
  }
  if (shape.signedGuard)
    replace("icmp ugt", "icmp sgt");
  if (!shape.recognized)
    replace("%scaled = mul", "%scaled = or");
  replace("WIDTH", std::to_string(width));
  replace("BOUND", std::to_string(width == 8 ? 60 : coefficient * 4 + 200));
  replace("COEFFICIENT", std::to_string(coefficient));
  replace("UP", (shape.subtract ? "-" : "") + std::to_string(coefficient - shape.descent));
  replace("DX", unchanged ? "0" : "1");
  replace("DOWN", unchanged ? "0" : (shape.subtract ? "-" : "") +
          std::to_string(shape.cycle ? coefficient - 1 : coefficient + shape.descent));
  if (!bounds) {
    replace("br i1 %xb, label %checky, label %exit", "br label %checky");
    replace("br i1 %yb, label %checkrank, label %exit", "br label %checkrank");
  }
  SMDiagnostic diagnostic;
  auto module = parseAssemblyString(text, diagnostic, context);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto &solver = **created;
  encode::Terms terms(solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  Function &function = *module->getFunction("f");
  DominatorTree dt(function);
  LoopInfo loops(dt);
  assert(loops.getTopLevelLoops().size() == 1);
  walker::Options options;
  return walker::ranking(*loops.getTopLevelLoops().front(), options, encoder, memory,
      [&](encode::Term query, llvm::ArrayRef<encode::Term> watch, std::vector<APInt> &values) {
        if (queries) ++*queries;
        auto answer = solver.checkSatAssuming({terms.solverTerm(query)});
        if (answer == camada::CheckResult::SAT) {
          vereda::solver::Model model(solver, terms);
          for (auto term : watch) {
            auto *value = model.value(term);
            assert(value);
            values.push_back(*value);
          }
        }
        return answer == camada::CheckResult::UNSAT;
      });
}

static bool rankTerms(camada::SMTSolver &s, encode::Terms &t, encode::Term next,
                      ArrayRef<encode::Term> pre, ArrayRef<encode::Term> post,
                      unsigned &proofs) {
  return walker::synthesise(t, next, pre, post,
      [&](encode::Term query, ArrayRef<encode::Term> watch, std::vector<APInt> &values) {
        auto answer = s.checkSatAssuming({t.solverTerm(query)});
        if (answer == camada::CheckResult::UNSAT) {
          ++proofs;
          return true;
        }
        assert(answer == camada::CheckResult::SAT);
        solver::Model model(s, t);
        for (auto term : watch) {
          auto *v = model.value(term);
          assert(v);
          values.push_back(*v);
        }
        return false;
      });
}

// Lexicographic descent needs no coefficient as large as the range of
// the second coordinate. One transition can reset it to any 64-bit value.
// The callback counts two distinct nonincrease certificates followed by
// the UNSAT residual. A single flattened weighted query cannot pass this.
static void arbitraryReset() {
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto &s = **created;
  encode::Terms t(s);
  auto word = s.mkBVSort(64);
  auto x = t.symbol("x", word), y = t.symbol("y", word);
  auto fresh = t.symbol("reset", word);
  auto zero = t.bv(0, 64), one = t.bv(1, 64);
  auto reset = t.eq(y, zero);
  auto nx = t.ite(reset, t.sub(x, one), x);
  auto ny = t.ite(reset, fresh, t.sub(y, one));
  unsigned proofs = 0;
  bool ranked = rankTerms(s, t, t.ugt(x, zero), {x, y}, {nx, ny}, proofs);
  assert(ranked && proofs == 3);
}

// Every step may also set any of the idle columns to any value. The cycling
// columns are pairs of a mode bit and a byte that counts down on
// every second step, from 0 to 255 again, so no rank exists. The two
// others trade one unit for two, in either direction, until one is below
// two. Only a weighted sum of them falls on every step.
static bool amongIdle(bool cycle) {
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto &s = **created;
  encode::Terms t(s);
  auto bit = s.mkBVSort(1), byte = s.mkBVSort(8);
  SmallVector<encode::Term> pre, post;
  auto next = t.boolean(true);
  auto name = [](const char *base, unsigned i) { return base + std::to_string(i); };
  for (unsigned i = 0; i < 24; ++i) {
    pre.push_back(t.symbol(name("idle", i), byte));
    post.push_back(t.symbol(name("set", i), byte));
  }
  auto one = t.bv(1, 8), two = t.bv(2, 8);
  if (cycle) {
    for (unsigned i = 0; i < 5; ++i) {
      auto mode = t.symbol(name("mode", i), bit), n = t.symbol(name("n", i), byte);
      auto counts = t.eq(mode, t.bv(1, 1));
      pre.append({mode, n});
      post.append({t.bvxor(mode, t.bv(1, 1)), t.ite(counts, t.sub(n, one), n)});
    }
  } else {
    auto x = t.symbol("x", byte), y = t.symbol("y", byte);
    auto swap = t.eq(t.symbol("swap", bit), t.bv(1, 1));
    auto limit = t.bv(100, 8);
    next = t.land(t.land(t.ule(two, x), t.ule(two, y)),
                  t.land(t.ule(x, limit), t.ule(y, limit)));
    pre.append({x, y});
    post.append({t.ite(swap, t.sub(x, two), t.add(x, one)),
                 t.ite(swap, t.add(y, one), t.sub(y, two))});
  }
  unsigned proofs = 0;
  return rankTerms(s, t, next, pre, post, proofs);
}

static bool rankInner(LLVMContext &context, const std::string &text) {
  SMDiagnostic diagnostic;
  auto module = parseAssemblyString(text, diagnostic, context);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla);
  assert(created);
  auto &solver = **created;
  encode::Terms terms(solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  Function &function = *module->getFunction("f");
  DominatorTree dt(function);
  LoopInfo loops(dt);
  auto *inner = loops.getTopLevelLoops().front()->getSubLoops().front();
  return walker::ranking(*inner, {}, encoder, memory,
      [&](encode::Term query, ArrayRef<encode::Term> watch, std::vector<APInt> &values) {
        auto answer = solver.checkSatAssuming({terms.solverTerm(query)});
        if (answer == camada::CheckResult::SAT) {
          vereda::solver::Model model(solver, terms);
          for (auto term : watch) {
            auto *v = model.value(term);
            assert(v);
            values.push_back(*v);
          }
        }
        return answer == camada::CheckResult::UNSAT;
      });
}

// The enclosing loop supplies a new step on every entry. The select's
// false operand is the tested value; the zero-reset twin permits stutter.
static bool selectEntry(unsigned width, bool reset, bool reverse) {
  LLVMContext context;
  std::string text = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i8 @__VERIFIER_nondet_uchar()
define void @f() {
entry:
  br label %outer
outer:
  %step = phi iWIDTH [1, %entry], [%selected, %latch]
  %i = phi i32 [0, %entry], [%ni, %latch]
  br label %inner
inner:
  %x = phi iWIDTH [100, %outer], [%nx, %body]
  %more = icmp sgt iWIDTH %x, 0
  br i1 %more, label %body, label %latch
body:
  %nx = sub iWIDTH %x, %step
  br label %inner
latch:
  %fresh = call i8 @__VERIFIER_nondet_uchar()
  %wide = zext i8 %fresh to iWIDTH
  %zero = icmp eq iWIDTH %wide, 0
  %selected = select i1 %zero, iWIDTH RESET, iWIDTH %wide
  %ni = add i32 %i, 1
  %again = icmp ult i32 %ni, 6
  br i1 %again, label %outer, label %exit
exit:
  ret void
})";
  if (reverse) {
    auto pos = text.find("%zero = icmp eq iWIDTH %wide, 0");
    text.replace(pos, std::string("%zero = icmp eq iWIDTH %wide, 0").size(),
                 "%zero = icmp ne iWIDTH 0, %wide");
    pos = text.find("select i1 %zero, iWIDTH RESET, iWIDTH %wide");
    text.replace(pos, std::string("select i1 %zero, iWIDTH RESET, iWIDTH %wide").size(),
                 "select i1 %zero, iWIDTH %wide, iWIDTH RESET");
  }
  for (auto [from, to] : {std::pair{"WIDTH", std::to_string(width)},
                          std::pair{"RESET", std::string(reset ? "1" : "0")}}) {
    size_t pos;
    while ((pos = text.find(from)) != std::string::npos)
      text.replace(pos, std::string(from).size(), to);
  }
  return rankInner(context, text);
}

// Two phis swap simultaneously. The Boolean phi must choose the nonzero
// value on every visit. Keeping the old choice stalls on the second visit.
static bool swapEntry(bool toggle, bool inside) {
  LLVMContext context;
  std::string text = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
define void @f(i32 %limit) {
entry:
  br label %outer
outer:
  %a = phi i32 [0, %entry], [%b, %latch]
  %b = phi i32 [1, %entry], [%a, %latch]
  %pick = phi i1 [true, %entry], [%next, %latch]
  %i = phi i32 [0, %entry], [%ni, %latch]
  OUTSIDE
  br label %inner
inner:
  %x = phi i32 [100, %outer], [%nx, %body]
  %more = icmp sgt i32 %x, 0
  br i1 %more, label %body, label %latch
body:
  INSIDE
  %nx = sub i32 %x, %step
  br label %inner
latch:
  %next = xor i1 %pick, TOGGLE
  %ni = add i32 %i, 1
  %again = icmp ult i32 %ni, %limit
  br i1 %again, label %outer, label %exit
exit:
  ret void
})";
  const char *select = "%step = select i1 %pick, i32 %b, i32 %a";
  text.replace(text.find("TOGGLE"), 6, toggle ? "true" : "false");
  text.replace(text.find("OUTSIDE"), 7, inside ? "" : select);
  text.replace(text.find("INSIDE"), 6, inside ? select : "");
  return rankInner(context, text);
}

int main() {
  arbitraryReset();
  assert(!amongIdle(true));
  assert(amongIdle(false));
  for (bool inside : {false, true}) {
    assert(swapEntry(true, inside));
    assert(!swapEntry(false, inside));
  }
  for (unsigned width : {32u, 64u})
    for (bool reverse : {false, true}) {
      assert(selectEntry(width, true, reverse));
      assert(!selectEntry(width, false, reverse));
    }
  struct Case {
    unsigned width, coefficient;
    bool unchanged, bounds, expected;
    Shape shape;
  };
  std::vector<Case> cases;
  for (unsigned width : {8u, 32u, 64u}) {
    cases.push_back({width, 3, false, true, true, {}});
    cases.push_back({width, 3, true, true, false, {}});
    cases.push_back({width, 3, false, false, false, {}});
    cases.push_back({width, 3, false, true, true, {.subtract = true}});
    cases.push_back({width, 3, false, true, true, {.subtract = true, .reverse = true}});
    cases.push_back({width, 3, false, true, false, {.cycle = true}});
    cases.push_back({width, 3, false, false, false, {.signedGuard = true}});
    cases.push_back({width, 3, false, true, true, {.recognized = false}});
  }
  // The exit multiplies the i8 header phi directly. With coefficient 17,
  // two extra bits cannot represent the reconstructed rank without wrapping.
  // Descent by 16 crosses the signed i10 boundary: (30, 10) -> (29, 11)
  // takes 520 to 504, while both modular i8 exit comparisons stay true.
  cases.push_back({8, 17, false, true, true, {.descent = 16}});
  cases.push_back({32, 17, false, true, true, {}});
  cases.push_back({64, 17, false, true, true, {}});
  for (unsigned i = 0; i < cases.size(); ++i) {
    const auto &c = cases[i];
    std::cerr << "case " << i << ": width " << c.width << " coefficient "
              << c.coefficient << '\n';
    assert(provesRank(c.width, c.coefficient, c.unchanged, c.bounds, c.shape) == c.expected);
  }
  unsigned once = 0, twice = 0;
  assert(!provesRank(8, 3, true, true, {}, &once));
  assert(!provesRank(8, 3, true, true, {.duplicate = true}, &twice));
  assert(once == twice);
}
