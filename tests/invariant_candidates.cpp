// The candidate producers (intervals.h, recurrences.h, affine.h) on
// small loops: what each proposes, and that a wrapping loop gets no interval.
#undef NDEBUG
#include "analysis/intervals.h"
#include "analysis/index_range.h"
#include "analysis/state_closure.h"
#include "analysis/affine.h"
#include "analysis/integer_rows.h"
#include "analysis/octagons.h"
#include "analysis/recurrences.h"
#include "analysis/source_invariant.h"
#include <llvm/ADT/STLExtras.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <cassert>
#include <set>
#include <string>
#include <tuple>

using namespace llvm;
using namespace vereda::analysis;

static LLVMContext ctx;

static std::unique_ptr<Module> parse(const std::string &body) {
  SMDiagnostic diagnostic;
  auto m = parseAssemblyString(R"(
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assume(i32)
)" + body, diagnostic, ctx);
  assert(m);
  return m;
}

static std::vector<std::string> described(std::vector<Candidate> cs) {
  std::vector<std::string> out;
  for (const Candidate &c : cs)
    out.push_back(c.describe());
  return out;
}

using Strings = std::vector<std::string>;

static void conditionalCounterBounds() {
  for (auto [predicate, edges, start, delta, expected] : {
           std::tuple{"ult i32 %i, 100", "label %body, label %exit", "0", "3", 2u},
           {"ugt i32 100, %i", "label %body, label %exit", "0", "3", 2u},
           {"uge i32 %i, 100", "label %exit, label %body", "0", "3", 2u},
           {"ule i32 %i, 100", "label %body, label %exit", "0", "3", 2u},
           {"slt i32 %i, 100", "label %body, label %exit", "0", "3", 0u},
           {"ult i32 %i, 2147483678", "label %body, label %exit", "2147483648", "3", 0u},
           {"ult i32 %i, 100", "label %body, label %exit", "0", "6", 0u}}) {
    std::string text = R"(
define i32 @main() {
entry:
  br label %head
head:
  %i = phi i32 [ START, %entry ], [ %inext, %body ]
  %j = phi i32 [ START, %entry ], [ %jnext, %body ]
  %more = icmp PREDICATE
  br i1 %more, EDGES
body:
  %inext = add i32 %i, 3
  %choice = call i32 @__VERIFIER_nondet_uint()
  %choose = icmp ne i32 %choice, 0
  %added = add i32 %j, DELTA
  %jnext = select i1 %choose, i32 %added, i32 %j
  br label %head
exit:
  ret i32 0
}
)";
    auto replace = [&](StringRef from, StringRef to) {
      size_t pos;
      while ((pos = text.find(from.str())) != std::string::npos)
        text.replace(pos, from.size(), to.str());
    };
    replace("START", start);
    replace("PREDICATE", predicate);
    replace("EDGES", edges);
    replace("DELTA", delta);
    auto module = parse(text);
    auto cs = recurrenceCandidates(*module->getFunction("main"), true);
    ConstantRange nonnegative(APInt(32, 0), APInt::getSignedMinValue(32));
    unsigned ranges = 0;
    for (const auto &c : cs)
      ranges += !c.modulus && c.allowed.size() == 1 && c.allowed.front() == nonnegative;
    assert(ranges == expected);
  }
}

// Unsigned order must survive differences larger than INT64_MAX in
// either direction. The increment here is a zero-extended boolean.
static void unsignedCountBounds() {
  auto module = parse(R"(
define void @main(i64 %n, i1 %coin) {
entry:
  br label %head
head:
  %i = phi i64 [ 0, %entry ], [ %inc, %body ]
  %s = phi i64 [ 0, %entry ], [ %add, %body ]
  %done = icmp ule i64 %n, %i
  br i1 %done, label %exit, label %body
body:
  %bit = zext i1 %coin to i64
  %add = add i64 %bit, %s
  %inc = add i64 %i, 1
  br label %head
exit:
  ret void
}
)");
  auto *f = module->getFunction("main");
  auto *i = &f->getEntryBlock().getNextNode()->front();
  auto *s = i->getNextNode();
  APInt zero(64, 0), max = APInt::getAllOnes(64);
  auto cs = recurrenceCandidates(*f, true);
  for (auto [left, right] : {std::pair<Value *, Value *>{s, i}, {i, f->getArg(0)}}) {
    auto bound = llvm::find_if(cs, [&](const Candidate &c) {
      return c.zeroExtendTerms && c.terms.size() == 2 &&
             c.terms[0].first == right && c.terms[1].first == left;
    });
    assert(bound != cs.end());
    assert(!refutedByValues(*bound, {{left, zero}, {right, max}}));
    assert(!refutedByValues(*bound, {{left, max}, {right, max}}));
    assert(refutedByValues(*bound, {{left, max}, {right, zero}}));
  }
}

// Numbering must survive reuse within a function and switches between functions.
static void descriptionText() {
  auto m = parse(R"(
@cell = global i32 0
define void @first(i32 %0) {
entry:
  br label %head
head:
  %1 = phi i32 [ %0, %entry ], [ %2, %head ]
  %2 = add i32 %1, 1
  br label %head
}
define void @second(i32 %seed) {
entry:
  br label %head
head:
  %0 = phi i32 [ %seed, %entry ], [ %1, %head ]
  %1 = add i32 %0, 1
  br label %head
}
)");
  ModuleSlotTracker slots(m.get(), false);
  for (const char *name : {"first", "second", "first"}) {
    auto *f = m->getFunction(name);
    auto *head = &*std::next(f->begin());
    Candidate c{head, {{&head->front(), APInt(32, 2)},
                       {m->getGlobalVariable("cell"), APInt::getAllOnes(32)}},
                {ConstantRange(APInt(32, 0), APInt(32, 1)),
                 ConstantRange(APInt(32, 3), APInt(32, 4))}};
    c.modulus = APInt(32, 5);
    c.ifSignedLE = {{f->getArg(0), ConstantInt::get(Type::getInt32Ty(ctx), 7)}};
    std::string expected = f->getName() == "first"
        ? "if %0 <=s 7 then 2*%1 + -1*@cell urem 5 in [0,1) or [3,4)"
        : "if %seed <=s 7 then 2*%0 + -1*@cell urem 5 in [0,1) or [3,4)";
    assert(c.describe(slots) == expected);
    assert(c.describe() == expected);
  }
}

// With literals 0 and 2 each unordered pair gets four scaled ranges
// and exactly one disequality. Each operand gets two literal exclusions,
// regardless of how many pairs mention it.
static void checkCellRelations(const std::vector<Candidate> &cs, StringRef header,
                               unsigned expected, unsigned cells) {
  std::set<std::string> relations, literals;
  std::set<std::pair<StringRef, StringRef>> distinct;
  for (const auto &c : cs) {
    if (c.terms.empty() || !isa<GlobalVariable>(c.terms.front().first))
      continue;
    if (c.terms.size() == 1 && c.allowed.size() == 1 &&
        (c.allowed.front() == ConstantRange(APInt(32, 0)).inverse() ||
         c.allowed.front() == ConstantRange(APInt(32, 2)).inverse())) {
      assert(c.header->getName() == header && c.terms.front().second.isOne());
      assert(literals.insert(c.describe()).second);
    }
    if (c.terms.size() != 2 || !isa<GlobalVariable>(c.terms[1].first))
      continue;
    assert(c.header->getName() == header && c.allowed.size() == 1);
    assert(relations.insert(c.describe()).second);
    if (c.allowed.front() == ConstantRange(APInt(32, 0)).inverse()) {
      assert(c.terms[0].second.isOne() && c.terms[1].second.isAllOnes());
      auto x = c.terms[0].first->getName(), y = c.terms[1].first->getName();
      assert(x != y && distinct.emplace(std::min(x, y), std::max(x, y)).second);
    } else
      assert(c.allowed.front() == ConstantRange(APInt(32, 0), APInt(32, 3)));
  }
  assert(relations.size() == expected);
  assert(distinct.size() == expected / 5);
  assert(literals.size() == 2 * cells);
}

// Calls select a local pair even when the stores live in different callees.
// A large writer is declined as a whole; escaping cells are never operands.
static void globalCellRelations() {
  auto make = [](unsigned count, bool escape) {
    std::string ir;
    for (unsigned n = 0; n < count; ++n)
      ir += "@g" + std::to_string(n) + " = global i32 0\n";
    ir += "declare void @escape(ptr)\n";
    for (unsigned n = 0; n < count; ++n)
      ir += "define void @write" + std::to_string(n) +
            "() { store i32 2, ptr @g" + std::to_string(n) + " ret void }\n";
    ir += "define void @main() { entry: br label %head\nhead:\n";
    for (unsigned n = 0; n < count; ++n)
      ir += "call void @write" + std::to_string(n) + "()\n";
    if (escape)
      ir += "call void @escape(ptr @g0)\n";
    ir += "br label %head }\n";
    return parse(ir);
  };
  for (auto [count, escape, expected] : {
           std::tuple{2u, false, 5u}, {8u, false, 140u},
           {9u, false, 0u}, {2u, true, 0u}}) {
    auto module = make(count, escape);
    auto eager = reachableCandidates(*module->getFunction("main"));
    assert(none_of(eager, [](const Candidate &c) { return c.terms.size() == 2; }));
    auto cs = reachableCandidates(*module->getFunction("main"), true);
    checkCellRelations(cs, "head", expected, expected ? count : 0);
  }
  // Filtering a singleton must not turn a nine-cell writer into an
  // eight-cell writer and thereby introduce pairs the old cap declined.
  auto capped = make(9, false);
  capped->getGlobalVariable("g8")->setInitializer(ConstantInt::get(Type::getInt32Ty(ctx), 2));
  auto cappedClaims = reachableCandidates(*capped->getFunction("main"), true);
  assert(none_of(cappedClaims, [](const Candidate &c) {
    return c.terms.size() == 2 && isa<GlobalVariable>(c.terms[0].first) &&
           isa<GlobalVariable>(c.terms[1].first);
  }));
  // Nine cells in total, but only the two i32 cells can be paired.
  auto widths = parse(R"(
@x = global i32 0
@y = global i32 0
@a = global i8 0
@b = global i16 0
@c = global i24 0
@d = global i40 0
@e = global i48 0
@f = global i56 0
@g = global i64 0
define void @main() {
entry:
  br label %head
head:
  store i32 2, ptr @x
  store i32 2, ptr @y
  store i8 2, ptr @a
  store i16 2, ptr @b
  store i24 2, ptr @c
  store i40 2, ptr @d
  store i48 2, ptr @e
  store i56 2, ptr @f
  store i64 2, ptr @g
  br label %head
}
)");
  checkCellRelations(reachableCandidates(*widths->getFunction("main"), true), "head", 5, 2);
  // Dead carried values cannot consume the two live registers' budget.
  std::string carried = "define void @main() { entry: br label %head\nhead:\n";
  for (unsigned n = 0; n < 9; ++n)
    carried += "%p" + std::to_string(n) + " = phi i32 [0, %entry], [2, %head]\n";
  carried += R"(
  %ok0 = icmp ule i32 %p0, 2
  %ok1 = icmp ule i32 %p1, 2
  %more = and i1 %ok0, %ok1
  br i1 %more, label %head, label %exit
exit:
  ret void
}
)";
  auto registers = parse(carried);
  auto claims = described(reachableCandidates(*registers->getFunction("main"), true));
  assert(is_contained(claims, std::string("%p0 + -2*%p1 in [0,3)")));
  auto mixed = parse(R"(
@g = global i32 0
define void @main() {
entry:
  br label %head
head:
  %p = phi i32 [0, %entry], [2, %head]
  store i32 2, ptr @g
  %more = icmp ule i32 %p, 2
  br i1 %more, label %head, label %exit
exit:
  ret void
}
)");
  auto cs = described(reachableCandidates(*mixed->getFunction("main"), true));
  assert(is_contained(cs, std::string("%p + -2*@g in [0,3)")));
  assert(is_contained(cs, std::string("@g + -2*%p in [0,3)")));
  auto *header = &*std::next(mixed->getFunction("main")->begin());
  auto *phi = &*header->phis().begin();
  auto *global = mixed->getGlobalVariable("g");
  Candidate probe{header, {{phi, APInt(32, 1)}, {global, APInt(32, -2, true)}},
                  {ConstantRange(APInt(32, 0), APInt(32, 3))}};
  CandidateValues values{{phi, APInt(32, 2)}, {global, APInt(32, 2)}};
  assert(refutedByValues(probe, values));
  values.erase(global);
  assert(!refutedByValues(probe, values));
  values.emplace(global, APInt::getSignedMaxValue(32));
  values.at(phi) = APInt(32, 0); // Wrapping -2*INT_MAX is 2, which is allowed.
  assert(!refutedByValues(probe, values));
  probe.allowed = {ConstantRange(APInt(32, 0)), ConstantRange(APInt(32, 2))};
  assert(!refutedByValues(probe, values));
  probe.modulus = APInt(32, 2);
  probe.allowed = {ConstantRange(APInt(32, 1))};
  assert(refutedByValues(probe, values));
  probe.ifSignedLE = {{phi, global}};
  assert(!refutedByValues(probe, values));
  auto eligibility = parse(R"(
@g = global i32 0
@other = global i32 0
@fixed = global i32 1
@unbounded = global i32 0
define i32 @main(i32 %input, i1 %more) {
entry:
  br label %head
head:
  %used = phi i32 [0, %entry], [2, %head]
  %dead = phi i32 [0, %entry], [1, %head]
  store i32 2, ptr @g
  store i32 %used, ptr @other
  store i32 1, ptr @fixed
  store i32 %input, ptr @unbounded
  br i1 %more, label %head, label %exit
exit:
  ret i32 %dead
}
)");
  bool mixedUsed = false;
  for (const Candidate &c : reachableCandidates(*eligibility->getFunction("main"), true)) {
    if (c.terms.size() != 2 || !any_of(c.terms, [](const auto &t) {
          return isa<GlobalVariable>(t.first);
        }))
      continue;
    for (const auto &[value, coefficient] : c.terms) {
      assert(value->getName() != "fixed" && value->getName() != "unbounded" &&
             value->getName() != "dead");
      mixedUsed |= value->getName() == "used";
    }
  }
  assert(mixedUsed);
}

// Mixed-width pairs that share no update must not consume the search
// before the final narrow and wide registers are compared.
static void sparseRegisterUpdates() {
  std::string ir = "define void @main() { entry: br label %head\nhead:\n";
  for (unsigned n = 0; n < 96; ++n) {
    std::string ty = n % 2 ? "i16" : "i32";
    ir += "%x" + std::to_string(n) + " = phi " + ty + " [0, %entry], [1, %body]\n";
  }
  ir += R"(
  %byte = phi i8 [0, %entry], [%low, %body]
  %word = phi i32 [0, %entry], [%next, %body]
  br label %body
body:
  %next = call i32 @__VERIFIER_nondet_uint()
  %low = trunc i32 %next to i8
  br label %head
}
)";
  auto module = parse(ir);
  auto cs = reachableCandidates(*module->getFunction("main"), true);
  assert(any_of(cs, [](const Candidate &c) {
    return c.witness && c.witness->origin == "register update field 0";
  }));
}

// Visit all PHI edges by predecessor, including one past the first
// four. Each shared doubling contributes exactly one detached operation.
static void sharedRegisterUpdates() {
  std::string ir = R"(
define void @main() {
entry:
  br label %head
head:
  %byte = phi i8 [0, %entry], [%low, %join]
  %word = phi i32 [0, %entry], [%wide, %join]
  %choice = call i32 @__VERIFIER_nondet_uint()
  switch i32 %choice, label %a [ i32 1, label %b
                                 i32 2, label %c
                                 i32 3, label %d
                                 i32 4, label %e ]
a: br label %join
b: br label %join
c: br label %join
d: br label %join
e:
  %v0 = call i32 @__VERIFIER_nondet_uint()
)";
  for (int n = 1; n <= 24; ++n) {
    auto prev = "%v" + std::to_string(n - 1);
    ir += "%v" + std::to_string(n) + " = add i32 " + prev + ", " + prev + "\n";
  }
  ir += R"(
  %field = trunc i32 %v24 to i8
  br label %join
join:
  %low = phi i8 [0, %a], [0, %b], [0, %c], [0, %d], [%field, %e]
  %wide = phi i32 [%v0, %e], [0, %d], [0, %c], [0, %b], [0, %a]
  br label %head
}
)";
  auto module = parse(ir);
  auto cs = reachableCandidates(*module->getFunction("main"), true);
  assert(any_of(cs, [](const Candidate &c) {
    return c.witness && c.witness->origin == "register update field 0" &&
           c.witness->instructions.size() == 26;
  }));
}

static void indexConditions() {
  auto module = parse(R"(
define internal void @require(i1 %ok) {
  br i1 %ok, label %yes, label %no
yes: ret void
no: unreachable
}
define i32 @index(i32 %x, i1 %choose) {
  %high = icmp ugt i32 %x, 9
  %low = xor i1 %high, true
  %eq = icmp eq i32 10, %x
  %both = or i1 %eq, %low
  %ok = select i1 %choose, i1 %both, i1 %eq
  call void @require(i1 %ok)
  ret i32 %x
}
)");
  auto &f = *module->getFunction("index");
  IndexRanges ranges;
  assert(ranges.magnitude(f.getArg(0), f.front().getTerminator()) == 10);
}

static void nestedCellRelations() {
  // Both CFG nesting and nesting across several calls exclude the entire
  // component. An independent flat loop still gets the original family.
  for (bool throughCalls : {false, true}) {
    std::string ir = R"(
@x = global i32 0
@y = global i32 0
define void @main() {
entry:
  %choice = call i32 @__VERIFIER_nondet_uint()
  %take = icmp ne i32 %choice, 0
  br i1 %take, label %outer, label %flat
outer:
  BODY
outer.back:
  %n = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %n, 0
  br i1 %more, label %outer, label %flat
flat:
  store i32 2, ptr @x
  store i32 2, ptr @y
  br label %flat
}
)";
    std::string body = throughCalls ? "call void @middle()\n br label %outer.back" : R"(
  br label %inner
inner:
  store i32 2, ptr @x
  store i32 2, ptr @y
  %v = call i32 @__VERIFIER_nondet_uint()
  %again = icmp ne i32 %v, 0
  br i1 %again, label %inner, label %outer.back
)";
    ir.replace(ir.find("BODY"), 4, body);
    if (throughCalls)
      ir += R"(
define void @middle() { call void @leaf() ret void }
define void @leaf() {
entry:
  br label %inner
inner:
  store i32 2, ptr @x
  store i32 2, ptr @y
  %n = call i32 @__VERIFIER_nondet_uint()
  %again = icmp ne i32 %n, 0
  br i1 %again, label %inner, label %exit
exit:
  ret void
}
)";
    auto module = parse(ir);
    checkCellRelations(reachableCandidates(*module->getFunction("main"), true), "flat", 5, 2);
  }
}

static void octagons() {
  auto check = [](StringRef text) {
    auto m = parse(text.str());
    return described(octagonCandidates(*m->getFunction("main")));
  };
  // Implication is modulo the source width. Duplicate nonconstant terms
  // must not silently lose their multiplicity, even for a prior equation.
  auto module = parse(R"(
@p = global i8 0
@q = global i8 0
define void @main(i8 %x, i8 %y, i1 %b) {
entry:
  ret void
}
)");
  auto *fn = module->getFunction("main");
  auto *head = &fn->getEntryBlock();
  auto *x = fn->getArg(0), *y = fn->getArg(1), *b = fn->getArg(2);
  APInt one(8, 1);
  Candidate sum{head, {{x, one}, {y, one}}, {ConstantRange(APInt(8, 0))}};
  assert(coversOctagon(sum, sum));
  Candidate empty{head, {}, {}};
  assert(!coversOctagon(empty, sum));
  assert(!coversOctagon(sum, empty));
  auto repeated = sum;
  repeated.terms.push_back({y, one});
  assert(!coversOctagon(repeated, sum));
  assert(!coversOctagon(sum, repeated));
  auto product = sum;
  product.positiveProduct = std::pair{x, y};
  assert(!coversOctagon(product, sum));
  auto equality = sum;
  equality.terms[1].second = -one;
  auto parity = sum;
  parity.modulus = APInt(8, 2);
  assert(coversOctagon(equality, parity));
  parity.modulus = APInt(8, 4);
  assert(!coversOctagon(equality, parity));

  // A unary bound follows from an earlier equation and another bound.
  // A relation added concurrently must first survive a step itself.
  Candidate ux{head, {{x, one}}, {ConstantRange(APInt(8, 1), APInt(8, 5))}};
  Candidate uy{head, {{y, one}}, ux.allowed};
  Candidate known[] = {equality, ux};
  assert(!coversOctagon(equality, uy));
  assert(!coversOctagon(ux, uy));
  assert(preferExistingBasis(uy, known, {}));
  assert(!preferExistingBasis(uy, {}, known));
  known[0].terms.emplace_back(y, -one);
  assert(!preferExistingBasis(uy, known, {}));
  known[0] = equality;
  known[0].terms.emplace_back(ConstantInt::get(x->getType(), 2), one);
  assert(!preferExistingBasis(uy, known, {}));
  uy.allowed[0] = ConstantRange(APInt(8, 3), APInt(8, 7));
  assert(preferExistingBasis(uy, known, {}));

  // Choosing a sparse basis is distinct from implication. Here p-q
  // does not bound p+q. Both changing coordinates are determined by
  // the queued equation, so only their independent bounds are needed
  // for the proposal basis. A repeated q has even total coefficient.
  auto *p = module->getGlobalVariable("p");
  auto *q = module->getGlobalVariable("q");
  Candidate pair{head, {{p, one}, {q, one}}, ux.allowed};
  Candidate relation{head, {{p, one}, {q, -one}}, sum.allowed};
  assert(!coversOctagon(relation, pair));
  assert(preferExistingBasis(pair, {}, relation));
  assert(!preferExistingBasis(pair, relation, {}));
  relation.terms.emplace_back(q, -one);
  assert(!preferExistingBasis(pair, {}, relation));
  relation.terms.back().second = APInt(8, 2);
  assert(preferExistingBasis(pair, {}, relation));
  relation.positiveProduct = std::pair{x, y};
  assert(!preferExistingBasis(pair, {}, relation));

  Candidate yes{head, {{b, APInt(1, 1)}}, {ConstantRange(APInt(1, 1))}};
  assert(coversOctagon(yes, yes));
  for (unsigned n : {0, 1}) {
    auto invalid = yes;
    invalid.modulus = APInt(1, n);
    assert(!coversOctagon(invalid, yes));
    assert(!coversOctagon(yes, invalid));
  }
  // The guard is signed. Widening past the signed upper endpoint too
  // early invents negative operands and destroys the odd stride.
  auto stride = check(R"(
define void @main(i32 %limit, i1 %coin) {
entry:
  %ok = icmp sle i32 %limit, 50000001
  br i1 %ok, label %head, label %done
head:
  %x = phi i32 [ 0, %entry ], [ %next, %back ]
  %trips = icmp slt i32 %x, %limit
  br i1 %trips, label %back, label %done
back:
  %a = add i32 %x, 3
  %b = add i32 %x, 6
  %next = select i1 %coin, i32 %a, i32 %b
  br label %head
done:
  ret void
}
)");
  assert(is_contained(stride, std::string("%x urem 3 in [0,1)")));

  auto literal = check(R"(
@g = internal global i32 4
define void @main(i1 %coin) {
entry:
  br label %head
head:
  %n = phi i32 [ 1, %entry ], [ %inc, %head ]
  %step = load i32, ptr @g
  %inc = add i32 %n, %step
  %k = select i1 %coin, i32 4, i32 12
  store i32 %k, ptr @g
  br label %head
}
)");
  assert(is_contained(literal, std::string("%n urem 4 in [1,2)")));
  // Keep many independent select results live at once. Each join changes
  // only one scalar. The explicit difference must survive even though its
  // operands never change range and the phis reverse their order.
  std::string wideJoin = R"(
define void @main(i8 %seed, i1 %coin) {
entry:
  %offset = add i8 %seed, 7
)";
  std::string phis = R"(
  br label %head
head:
  %hi = phi i8 [ %offset, %entry ], [ %hi, %head ]
  %lo = phi i8 [ %seed, %entry ], [ %lo, %head ]
)";
  for (unsigned i = 0; i < 512; ++i) {
    auto suffix = std::to_string(i);
    wideJoin += "  %s" + suffix + " = select i1 %coin, i8 0, i8 1\n";
    phis += "  %v" + suffix + " = phi i8 [ %s" + suffix +
            ", %entry ], [ %v" + suffix + ", %head ]\n";
  }
  auto joined = check(wideJoin + phis + "  br label %head\n}\n");
  assert(is_contained(joined, std::string("%lo + -1*%hi in [-7,-6)")));
  assert(is_contained(joined, std::string("%v511 in [0,2)")));

  // Parallel edge substitution. Updating the first phi before reading the
  // second would give {a,a}, losing the invariant a+b == 15.
  auto swap = check(R"(
define void @main() {
entry:
  br label %head
head:
  %a = phi i8 [ 3, %entry ], [ %b, %head ]
  %b = phi i8 [ 12, %entry ], [ %a, %head ]
  br label %head
}
)");
  assert(is_contained(swap, std::string("%b + %a in [15,16)")));
  auto cells = check(R"(
@g = global i32 1
define void @advance(i32 %amount) {
  %old = load i32, ptr @g
  %next = add i32 %old, %amount
  store i32 %next, ptr @g
  ret void
}
define void @main() {
entry:
  %x = alloca i32
  store i32 1, ptr %x
  br label %head
head:
  call void @advance(i32 4)
  %old = load i32, ptr %x
  %next = add i32 %old, 4
  store i32 %next, ptr %x
  br label %head
}
)");
  assert(is_contained(cells, std::string("@g urem 4 in [1,2)")));
  assert(is_contained(cells, std::string("%x urem 4 in [1,2)")));
  assert(is_contained(cells, std::string("%x + -1*@g in [0,1)")));
  // Neither 2^64 nor its high bit fits a signed machine integer. Preserve
  // the high-bit stride, but lose the odd factor in 6 at a possible wrap.
  auto wide = check(R"(
define void @main() {
entry:
  br label %head
head:
  %a = phi i64 [ -1, %entry ], [ %next, %head ]
  %b = phi i64 [ 1, %entry ], [ %sum, %head ]
  %c = phi i1 [ true, %entry ], [ %flip, %head ]
  %d = phi i128 [ 0, %entry ], [ %inc, %head ]
  %e = phi i8 [ 0, %entry ], [ %small, %head ]
  %next = add i64 %a, -9223372036854775808
  %sum = add i64 %b, 6
  %flip = xor i1 %c, true
  %inc = add i128 %d, 1
  %small = trunc i128 %inc to i8
  br label %head
}
)");
  assert(is_contained(wide, std::string("%a urem 9223372036854775808 in [9223372036854775807,-9223372036854775808)")));
  assert(is_contained(wide, std::string("%b urem 2 in [1,2)")));
  for (const auto &line : wide)
    assert(!StringRef(line).starts_with("%c ") && !StringRef(line).starts_with("%d ") &&
           !StringRef(line).starts_with("%e ") && !StringRef(line).starts_with("%b urem 6"));
  // The source arc crosses zero with stride 512. All bits of the
  // truncated values agree, including the sign bit and the i1 case.
  auto trunc = parse(R"(
define void @main(i1 %coin) {
entry:
  %p = select i1 %coin, i16 -111, i16 401
  %a = trunc i16 %p to i8
  %b = trunc i16 %p to i7
  %c = trunc i16 %p to i1
  %q = select i1 %coin, i16 -7, i16 5
  %d = trunc i16 %q to i7
  br label %head
head:
  %byte = phi i8 [ %a, %entry ], [ %a, %head ]
  %odd = phi i7 [ %b, %entry ], [ %b, %head ]
  %flag = phi i1 [ %c, %entry ], [ %c, %head ]
  %rem = phi i7 [ %d, %entry ], [ %d, %head ]
  br label %head
}
)");
  auto low = octagonCandidates(*trunc->getFunction("main"));
  unsigned fixed = 0;
  for (const Candidate &c : low) {
    unsigned w = c.allowed.front().getBitWidth();
    if (c.modulus)
      assert(c.modulus->getBitWidth() == w && c.modulus->ugt(1));
    if (c.terms.size() != 1)
      continue;
    if (c.terms.front().first->getName() == "rem")
      continue;
    assert(!c.modulus);
    assert(c.allowed.front().isSingleElement());
    assert(c.allowed.front().getLower() == APInt(16, 401).trunc(w));
    ++fixed;
  }
  assert(fixed == 3);
  assert(is_contained(described(low), std::string("%rem urem 4 in [1,2)")));
  // With no shared summaries this expands to 2^4096 leaf calls, and
  // recursive evaluation would require 4096 C++ stack frames.
  std::string deep = R"(
define void @main() {
entry:
  br label %head
head:
  %i = phi i32 [ 1, %entry ], [ %next, %head ]
  %next = call i32 @f0(i32 %i)
  br label %head
}
)";
  for (unsigned n = 0; n < 4096; ++n) {
    std::string call = "call i32 @f" + std::to_string(n + 1) + "(i32 %x)\n";
    deep += "define i32 @f" + std::to_string(n) + "(i32 %x) {\n"
            "%a = " + call + "%b = " + call + "ret i32 %b\n}\n";
  }
  deep += "define i32 @f4096(i32 %x) { %y = add i32 %x, 2 ret i32 %y }";
  assert(is_contained(check(deep), std::string("%i urem 2 in [1,2)")));
}

// This recurrence is not a constant delta: its two affine branch images
// preserve x+3*y=19 even after i8 wrap. z is deliberately unsupported.
static void affineHulls() {
  auto m = parse(R"(
define i32 @main(i1 %choice, i8 %unknown) {
entry:
  br label %head
head:
  %x = phi i8 [1, %entry], [%nx, %merge]
  %y = phi i8 [6, %entry], [%ny, %merge]
  %z = phi i8 [0, %entry], [%nz, %merge]
  br i1 %choice, label %left, label %right
left:
  %four = shl i8 %x, 2
  %nine = mul i8 9, %y
  %none = mul i8 %y, 0
  %same = add i8 %nine, %none
  %lx = add i8 %four, %same
  %twice = mul i8 %y, -2
  %ly = sub i8 %twice, %x
  br label %merge
right:
  %rx = add i8 %x, 3
  %ry = sub i8 %y, 1
  br label %merge
merge:
  %nx = phi i8 [%lx, %left], [%rx, %right]
  %ny = phi i8 [%ly, %left], [%ry, %right]
  %nz = udiv i8 %z, %unknown
  br label %head
}
)");
  auto cs = affineCandidates(*m->getFunction("main"));
  assert(cs.size() == 1);
  const auto &c = cs.front();
  assert(c.terms.size() == 2);
  assert(c.terms[0].first->getName() == "x");
  assert(c.terms[0].second == APInt(8, 1));
  assert(c.terms[1].first->getName() == "y");
  assert(c.terms[1].second == APInt(8, 3));
  assert(c.allowed.front() == ConstantRange(APInt(8, 19)));
  Candidate repeated = c;
  repeated.terms.push_back({c.terms[0].first, APInt(8, 2)});
  repeated.terms.push_back({c.terms[0].first, APInt(8, -2, true)});
  repeated.terms.push_back({ConstantInt::get(Type::getInt8Ty(ctx), 7), APInt(8, 1)});
  repeated.allowed[0] = ConstantRange(APInt(8, 26));
  std::reverse(repeated.terms.begin(), repeated.terms.end());
  assert(sameAffineEquality(c, repeated));
  repeated.allowed[0] = ConstantRange(APInt(8, 27));
  assert(!sameAffineEquality(c, repeated));
  // Destroying the relation on one predecessor must make the join top.
  auto text = std::string(R"(
define i32 @main(i1 %c) {
entry:
  br label %head
head:
  %x = phi i8 [0, %entry], [%nx, %body]
  %y = phi i8 [0, %entry], [%ny, %body]
  br label %body
body:
  %nx = add i8 %x, 1
  %a = add i8 %y, 3
  %b = add i8 %y, 4
  %ny = select i1 %c, i8 %a, i8 %b
  br label %head
}
)");
  auto top = parse(text);
  assert(affineCandidates(*top->getFunction("main")).empty());
  // Simultaneous swap, multiple entries, and a cast forgotten independently.
  auto swap = parse(R"(
define i32 @main(i1 %c, i16 %wide) {
entry:
  br i1 %c, label %one, label %two
one:
  br label %head
two:
  br label %head
head:
  %x = phi i8 [1, %one], [2, %two], [%y, %body]
  %y = phi i8 [2, %one], [1, %two], [%x, %body]
  %z = phi i8 [0, %one], [0, %two], [%cast, %body]
  br label %body
body:
  %cast = trunc i16 %wide to i8
  br label %head
}
)");
  auto swapped = affineCandidates(*swap->getFunction("main"));
  assert(swapped.size() == 1);
  assert(swapped[0].terms.size() == 2);
  assert(swapped[0].terms[0].second.isOne());
  assert(swapped[0].terms[1].second.isOne());
  assert(swapped[0].allowed[0] == ConstantRange(APInt(8, 3)));
}

// Exercise the analysis on symbolic parameters, cyclic nesting and calls
// whose LLVM function type differs from the callee's declared type.
static void affineParametersAndCalls() {
  auto m = parse(R"(
define void @main() {
  call void (...) @middle()
  ret void
}
define void @middle() {
  call void (...) @leaf(i8 7, i1 true)
  ret void
}
define void @leaf(i8 %seed, i1 %again) {
entry:
  br label %outer
outer:
  %x = phi i8 [%seed, %entry], [%ix, %back]
  %y = phi i8 [0, %entry], [%iy, %back]
  br label %inner
inner:
  %ix = phi i8 [%x, %outer], [%nx, %inner]
  %iy = phi i8 [%y, %outer], [%ny, %inner]
  %nx = add i8 %ix, 3
  %ny = sub i8 %iy, 1
  br i1 %again, label %inner, label %back
back:
  br i1 %again, label %outer, label %exit
exit:
  ret void
}
)");
  auto *site = cast<CallBase>(&m->getFunction("main")->getEntryBlock().front());
  assert(!site->getCalledFunction());
  auto cs = affineCandidates(*m->getFunction("main"));
  assert(!cs.empty());
  auto *leaf = m->getFunction("leaf");
  auto *outer = &*std::next(leaf->begin());
  auto *inner = &*std::next(leaf->begin(), 2);
  auto *x = &outer->front(), *y = x->getNextNode();
  Candidate expected{outer,
      {{x, APInt(8, 1)}, {y, APInt(8, 3)}, {leaf->getArg(0), APInt(8, -1, true)}},
      {ConstantRange(APInt(8, 0))}};
  assert(any_of(cs, [&](const Candidate &c) { return sameAffineEquality(c, expected); }));
  // Inner-loop parameters are independent of one another. Its equations
  // relate carried coordinates to both outer header values, not to seed.
  expected.header = inner;
  expected.terms = {{&inner->front(), APInt(8, 1)},
                    {inner->front().getNextNode(), APInt(8, 3)},
                    {x, APInt(8, -1, true)}, {y, APInt(8, -3, true)}};
  assert(any_of(cs, [&](const Candidate &c) { return sameAffineEquality(c, expected); }));
}

static void affinePropertyRelevance() {
  auto m = parse(R"(
declare void @reach_error()
define void @main(i1 %again) {
entry:
  call void @private()
  br label %head
head:
  %x = phi i32 [0, %entry], [%nx, %back]
  %y = phi i32 [0, %entry], [%ny, %back]
  %unused = phi i32 [0, %entry], [%nu, %back]
  %bad = icmp ne i32 %x, %y
  br i1 %bad, label %error, label %back
back:
  %nx = add i32 %x, 1
  %ny = add i32 %y, 1
  %nu = add i32 %unused, 3
  br i1 %again, label %head, label %exit
error:
  call void @reach_error()
  unreachable
exit:
  ret void
}
define void @private() {
entry:
  br label %head
head:
  %p = phi i32 [0, %entry], [%np, %head]
  %q = phi i32 [0, %entry], [%nq, %head]
  %np = add i32 %p, 1
  %nq = add i32 %q, 1
  br label %head
}
)");
  auto all = affineCandidates(*m->getFunction("main"));
  assert(all.size() > 1);
  auto cs = affineCandidates(*m->getFunction("main"), {true});
  assert(cs.size() == 1);
  assert(cs[0].header->getParent()->getName() == "main");
  assert(cs[0].terms.size() == 2);
  for (auto &[v, k] : cs[0].terms)
    assert(v->getName() == "x" || v->getName() == "y");
}

static void affineRelationLattice() {
  // A negative multiple beyond machine width leaves its small centered
  // remainder. The two rows span the same lattice after the shear.
  APInt huge = APInt::getOneBitSet(160, 130);
  std::vector<std::vector<APInt>> rows = {
      {APInt(160, 1), APInt(160, 5), APInt(160, 0)},
      {APInt(160, 1) - huge, APInt(160, 2) - 5 * huge, APInt(160, 1)}};
  integer_rows::reduceBasis(rows, 3);
  assert(rows[1][0].isOne() && rows[1][1].getSExtValue() == 2 && rows[1][2].isOne());

  for (unsigned width : {8u, 32u}) {
    std::string ir = R"(
define void @main() {
entry:
  br label %head
head:
  %c = phi TYPE [0, %entry], [%nc, %head]
  %b = phi TYPE [0, %entry], [%nb, %head]
  %a = phi TYPE [0, %entry], [%na, %head]
  %nc = add TYPE %c, 3
  %nb = add TYPE %b, 2
  %na = add TYPE %a, 1
  br label %head
}
)";
    size_t pos;
    while ((pos = ir.find("TYPE")) != std::string::npos)
      ir.replace(pos, 4, "i" + std::to_string(width));
    auto m = parse(ir);
    auto cs = affineCandidates(*m->getFunction("main"));
    assert(cs.size() == 2);
    // Since a advances by one, a saturated relation basis has determinant
    // +/-1 in the c,b coordinates. A merely primitive rational basis has
    // determinant 2 here, losing equalities after reduction modulo 2^w.
    APInt coefficients[2][3] = {{APInt(width, 0), APInt(width, 0), APInt(width, 0)},
                               {APInt(width, 0), APInt(width, 0), APInt(width, 0)}};
    for (unsigned i = 0; i < 2; ++i) {
      assert(cs[i].allowed[0] == ConstantRange(APInt(width, 0)));
      for (const auto &[v, k] : cs[i].terms) {
        unsigned j = v->getName() == "c" ? 0 : v->getName() == "b" ? 1 : 2;
        coefficients[i][j] = k;
      }
      assert((3 * coefficients[i][0] + 2 * coefficients[i][1] + coefficients[i][2]).isZero());
    }
    auto det = coefficients[0][0] * coefficients[1][1] -
               coefficients[0][1] * coefficients[1][0];
    assert(det.isOne() || det.isAllOnes());
  }
}

static void affineCallResults() {
  auto m = parse(R"(
define i32 @add(i32 %x, i32 %n) {
  %sum = add i32 %x, %n
  ret i32 %sum
}
define void @main() {
entry:
  br label %head
head:
  %a = phi i32 [0, %entry], [%na, %head]
  %b = phi i32 [0, %entry], [%nb, %head]
  %na = call i32 @add(i32 %a, i32 1)
  %nb = call i32 @add(i32 %b, i32 3)
  br label %head
}
)");
  auto cs = affineCandidates(*m->getFunction("main"));
  assert(cs.size() == 1 && cs[0].terms.size() == 2);
  assert(cs[0].terms[0].second == APInt(32, 3));
  assert(cs[0].terms[1].second.isAllOnes());

  // A mismatched call signature cannot transport the narrow return.
  auto mismatch = parse(R"(
define i8 @constant() {
  ret i8 0
}
define void @main() {
entry:
  br label %head
head:
  %a = phi i32 [0, %entry], [%na, %head]
  %na = call i32 @constant()
  br label %head
}
)");
  assert(affineCandidates(*mismatch->getFunction("main")).empty());
}

static void affineForgottenOperands() {
  // Every nonlinear result is a free direction in this domain. Its operand
  // cone cannot affect either that direction or the independent y == 2*x
  // relation. Check the retained coordinates, rather than a wall-time limit.
  std::string ir = R"(
define void @main() {
entry:
  br label %head
head:
  %x = phi i32 [0, %entry], [%nx, %head]
  %y = phi i32 [0, %entry], [%ny, %head]
  %noise = phi i32 [0, %entry], [%next_noise, %head]
  %nx = add i32 %x, 1
  %ny = add i32 %y, 2
)";
  std::string previous = "%noise";
  for (unsigned i = 0; i < 64; ++i) {
    std::string value = "%v" + std::to_string(i);
    ir += "  " + value + " = xor i32 " + previous + ", %x\n";
    previous = value;
  }
  ir += "  %next_noise = xor i32 " + previous + ", %y\n";
  ir += "  br label %head\n}\n";
  auto m = parse(ir);
  AffineStats stats;
  auto cs = affineCandidates(*m->getFunction("main"), {}, &stats);
  assert(stats.hulls == 1 && stats.coordinates == 4);
  assert(cs.size() == 1 && cs[0].terms.size() == 2);
  assert(cs[0].allowed[0] == ConstantRange(APInt(32, 0)));
  APInt x(32, 0), y(32, 0);
  for (const auto &[v, k] : cs[0].terms) {
    assert(v->getName() == "x" || v->getName() == "y");
    (v->getName() == "x" ? x : y) = k;
  }
  assert((x + 2 * y).isZero() && y[0]);

  // A shared forgotten result is still one coordinate. Forgetting each use
  // separately would lose the equality between these two header phis.
  auto shared = parse(R"(
define void @main() {
entry:
  br label %head
head:
  %a = phi i32 [0, %entry], [%opaque, %head]
  %b = phi i32 [0, %entry], [%opaque, %head]
  %opaque = mul i32 %a, %b
  br label %head
}
)");
  AffineStats sharedStats;
  auto equal = affineCandidates(*shared->getFunction("main"), {}, &sharedStats);
  assert(sharedStats.coordinates == 3);
  assert(equal.size() == 1 && equal[0].terms.size() == 2);
  assert(equal[0].allowed[0] == ConstantRange(APInt(32, 0)));
  assert((equal[0].terms[0].second + equal[0].terms[1].second).isZero());
  assert(equal[0].terms[0].second[0]);

  // A supported opcode with an unmodeled operand is also one opaque result,
  // not a fresh unknown at each use of an unsuccessfully inlined expression.
  auto address = parse(R"(
@address = global i8 0
define void @main() {
entry:
  br label %head
head:
  %a = phi i64 [0, %entry], [%opaque, %head]
  %b = phi i64 [0, %entry], [%opaque, %head]
  %opaque = add i64 ptrtoint (ptr @address to i64), 1
  br label %head
}
)");
  AffineStats addressStats;
  auto addressEqual = affineCandidates(*address->getFunction("main"), {}, &addressStats);
  assert(addressStats.coordinates == 3);
  assert(addressEqual.size() == 1 && addressEqual[0].terms.size() == 2);
  assert(addressEqual[0].allowed[0] == ConstantRange(APInt(64, 0)));
  assert((addressEqual[0].terms[0].second + addressEqual[0].terms[1].second).isZero());
  assert(addressEqual[0].terms[0].second[0]);
}

// Ten independently addressed cells in one writer. No comparison or
// header phi supplies a template. Each second load sees the first store.
static void affineCells() {
  std::string ir = R"(
@a = global [10 x i32] zeroinitializer
declare void @opaque()
define void @main(ptr %p) {
entry:
  br label %head
head:
)";
  for (unsigned i = 0; i < 10; ++i) {
    auto n = std::to_string(i);
    auto ptr = "ptr getelementptr ([10 x i32], ptr @a, i64 0, i64 " + n + ")";
    ir += "%x" + n + " = load i32, " + ptr + "\n";
    ir += "%y" + n + " = add i32 %x" + n + ", 1\n";
    ir += "store i32 %y" + n + ", " + ptr + "\n";
    if (i == 9) {
      ir += "%again = load i32, " + ptr + "\n";
      ir += "%twice = add i32 %again, 1\n";
      ir += "store i32 %twice, " + ptr + "\n";
    }
  }
  auto proposals = [&](std::string extra) {
    auto m = parse(ir + extra + "\nbr label %head\n}\n");
    auto cs = affineCandidates(*m->getFunction("main"));
    for (const auto &c : cs) {
      assert(c.memoryTerms.size() == 2);
      assert(c.terms.size() == 2);
      assert(c.allowed.front() == ConstantRange(APInt(32, 0)));
      auto ssa = c;
      ssa.memoryTerms.clear();
      assert(!sameAffineEquality(c, ssa));
      assert(!sourceInvariant(c));
      APInt total(32, 0);
      for (const auto &[v, k] : c.terms) {
        assert(c.cell(v));
        total += v->getName() == "x9" ? k * 2 : k;
      }
      assert(total.isZero());
    }
    return cs.size();
  };
  assert(proposals("") == 9);
  assert(proposals("store i8 0, ptr @a") == 8);
  assert(proposals("store i32 0, ptr %p") == 0);
  assert(proposals("call void @opaque()") == 0);

  auto invalid = parse(R"(
@pair = global [2 x i32] zeroinitializer
define void @main(ptr %ptr) {
  %dynamic = load i32, ptr %ptr
  %outside = load i32, ptr getelementptr (i8, ptr @pair, i64 8)
  %wide = load i64, ptr getelementptr (i8, ptr @pair, i64 4)
  %neg = load i32, ptr getelementptr (i8, ptr @pair, i64 -1)
  %vol = load volatile i32, ptr @pair
  %atomic = load atomic i32, ptr @pair monotonic, align 4
  ret void
}
)");
  for (auto &i : invalid->getFunction("main")->front())
    assert(!candidateCell(&i));
}

static void affineSelectImages() {
  for (unsigned offset : {1u, 2u}) {
    auto m = parse(R"(
define void @main() {
entry:
  br label %head
head:
  %x = phi i32 [0, %entry], [%nx, %head]
  %y = phi i32 [0, %entry], [%ny, %head]
  %random = call i32 @__VERIFIER_nondet_uint()
  %choose = icmp ne i32 %random, 0
  %tx = add i32 %x, 1
  %ty = add i32 %y, )" + std::to_string(offset) + R"(
  %nx = select i1 %choose, i32 %tx, i32 %ty
  %ny = add i32 %y, 1
  br label %head
}
)");
    auto cs = affineCandidates(*m->getFunction("main"));
    if (offset == 2) {
      // A nonzero image difference supplies an independent x direction.
      assert(cs.empty());
    } else {
      // The arms differ syntactically, but coincide under x == y. A select
      // must retain that equality rather than always forgetting its result.
      assert(cs.size() == 1 && cs[0].terms.size() == 2);
      assert(cs[0].allowed[0] == ConstantRange(APInt(32, 0)));
      assert((cs[0].terms[0].second + cs[0].terms[1].second).isZero());
      assert(cs[0].terms[0].second[0]);
    }
  }
}

// Values with the same destination must still take distinct snapshots.
// The first arm falls through to the second. The default is reachable
// exactly when the input range extends beyond the case list.
static void wideSwitchClosure() {
  auto check = [](unsigned count, unsigned limit, bool badLast, int expected) {
    std::string cases;
    for (unsigned n = 0; n < count; ++n) {
      const char *dest = badLast && n + 1 == count ? "error" : n % 2 ? "a" : "b";
      cases += "i32 " + std::to_string(n) + ", label %" + dest + "\n";
    }
    auto m = parse(R"(
      @x = global i32 0
      @y = global i32 0
      declare void @reach_error()
      define i32 @main() {
      entry:
        br label %loop
      loop:
        %v = call i32 @__VERIFIER_nondet_uint()
        %ok = icmp ult i32 %v, )" + std::to_string(limit) + R"(
        br i1 %ok, label %dispatch, label %done
      dispatch:
        switch i32 %v, label %error [
        )" + cases + R"(]
      a:
        store i32 1, ptr @x
        br label %b
      b:
        store i32 3, ptr @y
        br label %loop
      error:
        call void @reach_error()
        unreachable
      done:
        ret i32 0
      }
    )");
    std::vector<Candidate> proposals;
    ClosurePath path;
    bool proved = stateClosure(*m->getFunction("main"), proposals, path);
    assert(proved == (expected < 0));
    if (!proved) {
      assert(!path.inputs.empty());
      assert(path.inputs.back().second->equalsInt(expected));
    }
  };
  for (unsigned n : {127u, 128u, 129u}) {
    check(n, n, false, -1);
    check(n, n, true, n - 1);
    check(n, n + 1, false, n);
  }
  check(8192, 2, false, -1);
}

static void sharedRelation() {
  // Repeated uses double the coefficient, not the number of operands in
  // the final candidate. The shared phi also appears with opposite sign.
  std::string body = R"(
define void @f(i32 %n) {
entry:
  br label %header
header:
  %v0 = phi i32 [0, %entry], [%next, %header]
)";
  for (int i = 1; i <= 20; ++i) {
    auto in = "%v" + std::to_string(i - 1);
    body += "  %v" + std::to_string(i) + " = add i32 " + in + ", " + in + "\n";
  }
  auto m = parse(body + R"(
  %diff = sub i32 %v20, %v0
  %cond = icmp sgt i32 %diff, %n
  %next = add i32 %v0, 1
  br i1 %cond, label %header, label %exit
exit:
  ret void
}
)");
  auto &header = *m->getFunction("f")->getEntryBlock().getSingleSuccessor();
  auto rows = relationalCandidates(header);
  assert(any_of(rows, [&](const Candidate &c) {
    return c.terms.size() == 2 && c.terms[0].first == &header.front() &&
           c.terms[0].second == (1u << 20) - 1 &&
           c.terms[1].first == header.getParent()->getArg(0) &&
           c.terms[1].second.isAllOnes();
  }));
}

int main() {
  sharedRelation();
  wideSwitchClosure();
  octagons();
  affineHulls();
  affineCells();
  affineForgottenOperands();
  affineSelectImages();
  affineParametersAndCalls();
  affineRelationLattice();
  affineCallResults();
  affinePropertyRelevance();
  nestedCellRelations();
  globalCellRelations();
  sparseRegisterUpdates();
  sharedRegisterUpdates();
  indexConditions();
  descriptionText();
  conditionalCounterBounds();
  unsignedCountBounds();
  // A flag set only where it is already set stays 0 (const.c).
  auto flag = parse(R"(
define i32 @main() {
entry:
  br label %head
head:
  %s = phi i32 [ 0, %entry ], [ %s1, %latch ]
  %c = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %c, 0
  br i1 %more, label %body, label %exit
body:
  %zero = icmp eq i32 %s, 0
  br i1 %zero, label %latch, label %bump
bump:
  %inc = add i32 %s, 1
  br label %latch
latch:
  %s1 = phi i32 [ %inc, %bump ], [ %s, %body ]
  br label %head
exit:
  ret i32 %s
}
)");
  assert(described(intervalCandidates(*flag->getFunction("main"))) == Strings{"%s in [0,1)"});

  // Guard and modulus are part of identity, not merely diagnostic text.
  auto plain = intervalCandidates(*flag->getFunction("main")).front();
  auto guarded = plain;
  auto *zero = ConstantInt::get(Type::getInt32Ty(ctx), 0);
  auto *one = ConstantInt::get(Type::getInt32Ty(ctx), 1);
  guarded.ifSignedLE = std::make_pair(zero, one);
  assert(!(guarded == plain));
  auto otherGuard = guarded;
  otherGuard.ifSignedLE = std::make_pair(one, zero);
  assert(!(guarded == otherGuard));
  auto remainder = plain;
  remainder.modulus = APInt(32, 3);
  assert(!(remainder == plain));
  assert(guarded.describe().starts_with("if 0 <=s 1 then "));

  // A vacuous implication must not be exported as its false consequent.
  auto debug = CloneModule(*flag);
  auto &debugFunction = *debug->getFunction("main");
  auto exported = intervalCandidates(debugFunction).front();
  DIBuilder dib(*debug);
  auto *file = dib.createFile("guard.c", "/");
  dib.createCompileUnit(dwarf::DW_LANG_C, file, "test", false, "", 0);
  auto *sp = dib.createFunction(file, "main", "main", file, 1,
      dib.createSubroutineType(dib.getOrCreateTypeArray({})), 1,
      DINode::FlagPrototyped, DISubprogram::SPFlagDefinition);
  debugFunction.setSubprogram(sp);
  auto *type = dib.createBasicType("int", 32, dwarf::DW_ATE_signed);
  auto *variable = dib.createAutoVariable(sp, "s", file, 2, type);
  auto *location = DILocation::get(ctx, 10, 3, sp);
  auto *header = const_cast<BasicBlock *>(exported.header);
  header->getTerminator()->setDebugLoc(location);
  dib.insertDbgValueIntrinsic(&header->front(), variable, dib.createExpression(), location,
                              std::next(header->front().getIterator()));
  dib.finalize();
  exported.allowed = {ConstantRange(APInt(32, 1))};
  assert(sourceInvariant(exported));
  exported.ifSignedLE = std::make_pair(one, zero);
  assert(sourceInvariant(exported)->second == "!(1LL <= 0LL) || ((s == 1LL))");

  // The exit test is a widening threshold, and narrowing recovers the bound;
  // the branch on c > 1000 is then never taken, so st stays 0.
  auto counter = parse(R"(
define i32 @main() {
entry:
  br label %head
head:
  %c = phi i32 [ 0, %entry ], [ %inc, %latch ]
  %st = phi i32 [ 0, %entry ], [ %st1, %latch ]
  %in = icmp slt i32 %c, 1000
  br i1 %in, label %body, label %exit
body:
  %over = icmp sgt i32 %c, 1000
  br i1 %over, label %set, label %latch
set:
  br label %latch
latch:
  %st1 = phi i32 [ 1, %set ], [ %st, %body ]
  %inc = add i32 %c, 1
  br label %head
exit:
  ret i32 %st
}
)");
  assert(described(intervalCandidates(*counter->getFunction("main"))) ==
         (Strings{"%c in [0,1001)", "%st in [0,1)"}));

  // An unbounded i8 counter wraps through every value: no candidate. An
  // assumed bound on the loop's input carries into the loop.
  auto wrap = parse(R"(
define i32 @main() {
entry:
  %x = call i32 @__VERIFIER_nondet_uint()
  %small = icmp ult i32 %x, 10
  %a = zext i1 %small to i32
  call void @__VERIFIER_assume(i32 %a)
  br label %head
head:
  %b = phi i8 [ 0, %entry ], [ %b1, %head ]
  %y = phi i32 [ %x, %entry ], [ %y1, %head ]
  %b1 = add i8 %b, 1
  %fifty = icmp eq i32 %y, 50
  %y1 = select i1 %fifty, i32 0, i32 %y
  %c = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %c, 0
  br i1 %more, label %head, label %exit
exit:
  ret i32 %y
}
)");
  assert(described(intervalCandidates(*wrap->getFunction("main"))) == Strings{"%y in [0,10)"});

  // Direct scalar cells use the entry's initializer and whole-object stores.
  // Unknown calls and escaping or partial accesses give no cell candidate.
  auto cell = [](const std::string &decl, const std::string &body,
                 const std::string &name = "main") {
    return parse("@cell = global i32 0\n" + decl + "\ndefine i32 @" + name + R"(() {
entry:
  br label %head
head:
  %n = load i32, ptr @cell
)" + body + R"(
  br label %head
}
)");
  };
  auto scalar = cell("", R"(
  %small = icmp slt i32 %n, 1000
  br i1 %small, label %body, label %exit
exit:
  ret i32 %n
body:
  %reload = load i32, ptr @cell
  %next = add i32 %reload, 1
  store i32 %next, ptr @cell
)");
  assert(described(intervalCandidates(*scalar->getFunction("main"))) ==
         Strings{"@cell in [0,1001)"});
  auto overwritten = cell("", R"(
  store i32 100, ptr @cell
  %small = icmp slt i32 %n, 50
  br i1 %small, label %latch, label %exit
exit:
  ret i32 %n
latch:
)");
  assert(described(intervalCandidates(*overwritten->getFunction("main"))) ==
         (Strings{"@cell in [0,101)", "@cell in [0,1) or [100,101)"}));

  // A promoted cell can retain itself or choose adjacent and disjoint
  // constants. Preserve the hole even across the signed boundary at zero.
  auto promoted = parse(R"(
define i32 @main() {
entry:
  br label %head
head:
  %s = phi i32 [ -1, %entry ], [ %next, %head ]
  %input = call i32 @__VERIFIER_nondet_uint()
  %a = icmp eq i32 %input, 1
  %b = icmp eq i32 %input, 2
  %keep = select i1 %a, i32 0, i32 %s
  %next = select i1 %b, i32 7, i32 %keep
  br label %head
}
)");
  auto domains = described(intervalCandidates(*promoted->getFunction("main")));
  assert(is_contained(domains, "%s in [-1,1) or [7,8)"));
  auto initialized = cell("", "");
  assert(described(intervalCandidates(*initialized->getFunction("main"))) ==
         Strings{"@cell in [0,1)"});
  auto other = cell("", "", "other");
  assert(described(intervalCandidates(*other->getFunction("other"))) ==
         Strings{"@cell in [0,1)"});
  auto havoc = cell("declare void @write()", "call void @write()");
  assert(intervalCandidates(*havoc->getFunction("main")).empty());
  auto definedWrite = cell("define void @write() { store i32 1, ptr @cell ret void }",
                           "call void @write()");
  assert(described(intervalCandidates(*definedWrite->getFunction("main"))) ==
         Strings{"@cell in [0,2)"});
  // A call inside a loop receives each growing cell range, then its return
  // state feeds the next header visit. Reusing an earlier input is invalid.
  auto bump = cell(R"(
define void @bump() {
  %old = load i32, ptr @cell
  %next = add i32 %old, 1
  store i32 %next, ptr @cell
  ret void
}
)", R"(
  %small = icmp slt i32 %n, 1000
  br i1 %small, label %body, label %exit
exit:
  ret i32 %n
body:
  call void @bump()
)");
  assert(described(intervalCandidates(*bump->getFunction("main"))) ==
         Strings{"@cell in [0,1001)"});
  auto readOnly = cell("declare void @read() memory(read)", "call void @read()");
  assert(described(intervalCandidates(*readOnly->getFunction("main"))) ==
         Strings{"@cell in [0,1)"});
  auto escape = cell("declare void @escape(ptr)", "call void @escape(ptr @cell)");
  assert(intervalCandidates(*escape->getFunction("main")).empty());
  auto partial = cell("", "store i8 1, ptr @cell");
  assert(intervalCandidates(*partial->getFunction("main")).empty());
  auto atomic = cell("", "store atomic i32 1, ptr @cell seq_cst, align 4");
  assert(intervalCandidates(*atomic->getFunction("main")).empty());

  // i = {0,+,1}, j = {5,+,2}, k = {n,+,3}: 2i - j = -5 and 3i - k + n = 0.
  auto recurrences = parse(R"(
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_uint()
  br label %head
head:
  %i = phi i32 [ 0, %entry ], [ %i1, %head ]
  %j = phi i32 [ 5, %entry ], [ %j1, %head ]
  %k = phi i32 [ %n, %entry ], [ %k1, %head ]
  %i1 = add i32 %i, 1
  %j1 = add i32 %j, 2
  %k1 = add i32 %k, 3
  %c = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %c, 0
  br i1 %more, label %head, label %exit
exit:
  ret i32 %k
}
)");
  assert(described(recurrenceCandidates(*recurrences->getFunction("main"))) ==
         (Strings{"2*%i + -1*%j in [-5,-4)", "3*%i + -1*%k + %n in [0,1)"}));
  // Discover the loop through callers, once even with two call sites.
  // An unreachable loop is not a source of candidates.
  flag->getFunction("main")->setName("count");
  std::string called;
  raw_string_ostream os(called);
  flag->print(os, nullptr);
  os << R"(
define i32 @caller() {
  %a = call i32 @count()
  %b = call i32 @count()
  ret i32 %b
}
define i32 @start() {
  %a = call i32 @caller()
  ret i32 %a
}
define i32 @unreachable() {
entry:
  br label %head
head:
  %x = phi i32 [0, %entry], [0, %head]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %head, label %exit
exit:
  ret i32 %x
}
)";
  auto reachable = parse(called.substr(called.find("define")));
  auto cs = reachableCandidates(*reachable->getFunction("start"));
  assert(described(cs) == Strings{"%s in [0,1)"});
  assert(cs.front().header->getParent() == reachable->getFunction("count"));

  // Conditional increments merge on the same edges; entry differences may
  // have two independent symbolic starts. A mismatched increment changes the slope.
  auto differences = parse(R"(
define i32 @main(i32 %a, i32 %b, i1 %choose, i1 %more) {
entry:
  br label %head
head:
  %x = phi i32 [ %a, %entry ], [ %xn, %latch ]
  %y = phi i32 [ %b, %entry ], [ %yn, %latch ]
  br i1 %choose, label %bump, label %latch
bump:
  %xi = add i32 %x, 1
  %yi = add i32 %y, 1
  br label %latch
latch:
  %xn = phi i32 [ %x, %head ], [ %xi, %bump ]
  %yn = phi i32 [ %y, %head ], [ %yi, %bump ]
  br i1 %more, label %head, label %exit
exit:
  ret i32 %xn
}
)");
  assert(described(affineCandidates(*differences->getFunction("main"))) ==
         (Strings{"%x + -1*%y + -1*%a + %b in [0,1)"}));
  auto *bumpBlock = &*std::next(differences->getFunction("main")->begin(), 2);
  auto *yi = cast<BinaryOperator>(&*std::next(bumpBlock->begin()));
  yi->setOperand(1, ConstantInt::get(yi->getType(), 2));
  assert(described(affineCandidates(*differences->getFunction("main"))) ==
         (Strings{"2*%x + -1*%y + -2*%a + %b in [0,1)"}));

  // Each counter converts the condition itself. The two conversions are one
  // value, also through further operations on it.
  auto shared = parse(R"(
define i32 @main(i32 %a, i32 %b, i32 %k, i1 %choose, i1 %more) {
entry:
  br label %head
head:
  %x = phi i32 [ %a, %entry ], [ %xn, %head ]
  %y = phi i32 [ %b, %entry ], [ %yn, %head ]
  %xc = zext i1 %choose to i32
  %xm = mul i32 %xc, %k
  %xn = add i32 %x, %xm
  %yc = zext i1 %choose to i32
  %ym = mul i32 %k, %yc
  %yn = add i32 %y, %ym
  br i1 %more, label %head, label %exit
exit:
  ret i32 %xn
}
)");
  assert(affineCandidates(*shared->getFunction("main")).size() == 1);
  auto *head = &*std::next(shared->getFunction("main")->begin());
  auto *conversion = cast<ZExtInst>(&*std::next(head->begin(), 5));
  conversion->setOperand(0, shared->getFunction("main")->getArg(4));
  assert(affineCandidates(*shared->getFunction("main")).empty());

  // The second call grows the shared return range. Revisiting the first
  // changes its SSA value even though neither call modifies the globals.
  auto sharedReturn = parse(R"(
@cell = global i32 0
define i32 @id(i32 %x) {
  ret i32 %x
}
define i32 @main(i1 %repeat) {
entry:
  %early = call i32 @id(i32 2)
  br label %later
later:
  %late = call i32 @id(i32 7)
  br label %use
use:
  %test = icmp ule i32 %early, 7
  br i1 %test, label %save, label %exit
save:
  store i32 %early, ptr @cell
  br label %head
head:
  br i1 %repeat, label %head, label %exit
exit:
  ret i32 %late
}
)");
  assert(described(intervalCandidates(*sharedReturn->getFunction("main"))) ==
         Strings{"@cell in [2,8)"});

  // Both call contexts contribute, including a context that widens the cell.
  std::string contextsIR = R"(
@cell = global i32 0
define i32 @loop(i32 %start) {
entry:
  store i32 %start, ptr @cell
  br label %head
head:
  %n = load i32, ptr @cell
  %c = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %c, 0
  br i1 %more, label %head, label %exit
exit:
  ret i32 %n
}
define i32 @start() {
  %a = call i32 @loop(i32 0)
  %b = call i32 @loop(i32 3)
  ret i32 %b
}
)";
  auto contexts = parse(contextsIR);
  assert(described(intervalCandidates(*contexts->getFunction("start"))) ==
         Strings{"@cell in [0,4)"});
  contextsIR.replace(contextsIR.find("%b = call i32 @loop(i32 3)"),
                     std::string("%b = call i32 @loop(i32 3)").size(),
                     "%unknown = call i32 @__VERIFIER_nondet_uint()\n"
                     "  %b = call i32 @loop(i32 %unknown)");
  auto unknownContext = parse(contextsIR);
  assert(intervalCandidates(*unknownContext->getFunction("start")).empty());

  // A mismatched direct call still reaches its callee. Missing or differently
  // typed actuals are unknown; extra actuals do not bind another formal.
  auto arguments = [&](const std::string &call) {
    return parse(R"(
@cell = global i32 0
define i32 @loop(i32 %start) {
entry:
  store i32 %start, ptr @cell
  br label %head
head:
  %n = load i32, ptr @cell
  %c = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %c, 0
  br i1 %more, label %head, label %exit
exit:
  ret i32 %n
}
define i32 @start() {
  %result = )" + call + R"(
  ret i32 %result
}
)");
  };
  auto missing = arguments("call i32 () @loop()");
  assert(intervalCandidates(*missing->getFunction("start")).empty());
  auto wrongType = arguments("call i32 (i64) @loop(i64 3)");
  assert(intervalCandidates(*wrongType->getFunction("start")).empty());
  auto extra = arguments("call i32 (i32, i32) @loop(i32 3, i32 99)");
  assert(described(intervalCandidates(*extra->getFunction("start"))) ==
         Strings{"@cell in [3,4)"});

}
