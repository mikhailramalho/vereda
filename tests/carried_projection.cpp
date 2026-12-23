// Projection is an exact consequence on every exit edge, at the IR width.
#undef NDEBUG
#include "analysis/source_invariant.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
using namespace llvm;
using namespace vereda::analysis;
int main() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    define void @f(i1 %choose, i1 %again, i8 %n, i8 %m) {
    entry: br label %prior
    prior:
      %x = phi i8 [0, %entry], [%xn, %body]
      %y = phi i8 [0, %entry], [%xn, %body]
      %i = phi i8 [0, %entry], [%xn, %body]
      %u = phi i8 [0, %entry], [%xn, %body]
      %v = phi i8 [0, %entry], [%xn, %body]
      br i1 %choose, label %a, label %body
    body:
      %bit = and i8 %x, 1
      %xn = add i8 %x, 1
      br i1 %again, label %prior, label %b
    a:
      %acopy = phi i8 [%x, %prior]
      br i1 %choose, label %left, label %right
    left: br label %merge
    right: br label %merge
    merge:
      %merged = phi i8 [%acopy, %left], [%acopy, %right]
      br label %exit
    b:
      %bcopy = phi i8 [%x, %body]
      br label %exit
    exit:
      %copy = phi i8 [%merged, %merge], [%bcopy, %b]
      br label %later
    later:
      %k = phi i8 [%copy, %exit], [%kn, %later]
      %j = phi i8 [0, %exit], [%jn, %later]
      %kn = sub i8 %k, 1
      %jn = add i8 %j, 1
      br i1 %again, label %later, label %done
    done: ret void
    }
  )", error, context);
  assert(module);
  auto &f = *module->getFunction("f");
  auto value = [&](StringRef name) -> Value * {
    for (auto &b : f) for (auto &i : b) if (i.getName() == name) return &i;
    llvm_unreachable("missing value");
  };
  auto *x = value("x"), *y = value("y"), *i = value("i");
  auto *u = value("u"), *v = value("v"), *k = value("k"), *j = value("j");
  auto *copy = cast<PHINode>(value("copy"));
  auto *prior = cast<Instruction>(x)->getParent();
  auto *later = cast<Instruction>(k)->getParent();
  APInt one(8, 1), zero(8, 0);
  // Reusing the same function for multiple headers must retain the order
  // of the modular subset even on a second request for the same header.
  WitnessProposals proposals;
  for (auto *v : {x, k, x}) {
    auto *header = cast<PHINode>(v)->getParent();
    HeaderRanges ranges;
    ranges.try_emplace(v, ConstantRange(zero));
    auto all = proposals.collect(*header, ranges, false);
    auto subset = proposals.collect(*header, ranges, true);
    assert(all.size() > subset.size());
    if (v == x)
      assert(!subset.empty());
    llvm::erase_if(all, [](const Candidate &c) { return !c.modulus; });
    assert(all == subset);
  }
  Candidate link{later, {{copy, one}, {k, -one}, {j, -one}}, {ConstantRange(zero)}};
  Candidate first{prior, {{i, one}, {u, -one}, {x, -one}}, {ConstantRange(zero)}};
  Candidate second{prior, {{u, one}, {v, -one}}, {ConstantRange(zero)}};
  Candidate third{prior, {{v, one}, {x, -one}}, {ConstantRange(zero)}};
  Candidate range{prior, {{i, one}}, {ConstantRange(zero, APInt(8, 11))}};
  std::vector<const Candidate *> checked{&link, &first, &second, &third, &range};
  auto hasProjection = [&](unsigned coefficient = 2u) {
    for (const auto &c : carriedInvariants(checked)) {
      if (c.allowed != range.allowed || c.modulus != range.modulus ||
          c.ifSignedLE != range.ifSignedLE || c.terms.size() != 2) continue;
      bool good = true;
      for (const auto &[value, a] : c.terms)
        good &= (value == k || value == j) && a == coefficient;
      if (good) return true;
    }
    return false;
  };
  assert(hasProjection()); // Three hidden counters, two agreeing exit chains.
  copy->setIncomingValue(0, x);
  copy->setIncomingValue(1, x);
  assert(hasProjection()); // Direct merged exits too.
  range.modulus = APInt(8, 7);
  range.ifSignedLE = std::pair<const Value *, const Value *>{f.getArg(2), f.getArg(3)};
  assert(hasProjection()); // Guards and remainders survive all substitutions.
  range.modulus.reset();
  range.ifSignedLE.reset();
  copy->setIncomingValue(1, y);
  assert(!hasProjection()); // The other snapshot has no checked relation.
  copy->setIncomingValue(1, ConstantInt::get(context, zero));
  assert(carriedInvariants(checked).empty()); // Bypass is not a header visit.
  copy->setIncomingValue(1, x);
  third.terms[0].second = APInt(8, 2);
  assert(!hasProjection()); // An even coefficient has no modular inverse.
  third.terms[0].second = one;
  third.ifSignedLE = std::pair<const Value *, const Value *>{x, y};
  assert(!hasProjection()); // Conditional equalities cannot be pivots.
  third.ifSignedLE.reset();
  third.modulus = APInt(8, 7);
  assert(!hasProjection()); // Nor can remainder equalities.
  copy->setIncomingValue(1, value("xn"));
  assert(carriedInvariants(checked).empty()); // Updated body value, not a snapshot.
  copy->setIncomingValue(1, copy);
  assert(carriedInvariants(checked).empty()); // Cyclic copy chains terminate.
  copy->setIncomingValue(1, y);
  Candidate xr{prior, {{x, one}}, range.allowed};
  Candidate yr{prior, {{y, one}}, range.allowed};
  auto common = carriedInvariants({&link, &xr, &yr});
  assert(common.size() == 1); // Different snapshots can agree after projection.
  assert(common.front().terms.size() == 2);
  for (const auto &[value, a] : common.front().terms)
    assert((value == k || value == j) && a == one);
  xr.terms.emplace_back(f.getArg(2), one);
  xr.terms.emplace_back(f.getArg(3), one);
  yr.terms.emplace_back(f.getArg(3), one);
  yr.terms.emplace_back(f.getArg(2), one);
  xr.terms.emplace_back(ConstantInt::get(context, APInt(8, 3)), one);
  yr.terms.emplace_back(ConstantInt::get(context, one), APInt(8, 3));
  assert(carriedInvariants({&link, &xr, &yr}).size() == 1);
  yr.allowed = {ConstantRange(zero, APInt(8, 12))};
  assert(carriedInvariants({&link, &xr, &yr}).empty());
  // A later pivot depends on substituting the earlier row first. The
  // remaining v coefficient is -3, an odd unit rather than +/-1.
  copy->setIncomingValue(1, x);
  second.terms = {{u, one}, {i, one}, {v, -one}};
  third.terms = {{u, one}, {v, one}, {x, -one}};
  third.modulus.reset();
  assert(hasProjection(1)); // i = x follows after eliminating u and v.

}
