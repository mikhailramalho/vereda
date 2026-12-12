// The candidate producers (intervals.h, recurrences.h, differences.h) on
// small loops: what each proposes, and that a wrapping loop gets no interval.
#undef NDEBUG
#include "analysis/intervals.h"
#include "analysis/recurrences.h"
#include "analysis/differences.h"
#include "analysis/source_invariant.h"
#include "analysis/path_equalities.h"
#include <llvm/ADT/STLExtras.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <cassert>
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
    // The stride-three source has its own distance from START and
    // overshoot bound, independent of the conditional updates of j.
    unsigned conditional = 0, distance = 0, overshoot = 0;
    for (const auto &c : cs) {
      if (c.modulus || c.allowed.size() != 1)
        continue;
      if (c.allowed.front() == nonnegative) {
        if (any_of(c.terms, [](const auto &t) { return t.first->getName() == "j"; }))
          ++conditional;
        else {
          assert(c.terms.size() == 2 && c.terms.front().first->getName() == "i");
          ++distance;
        }
      }
      unsigned upper = StringRef(predicate).starts_with("ule") ? 4 : 3;
      if (c.allowed.front() == ConstantRange(APInt::getSignedMinValue(32), APInt(32, upper))) {
        assert(c.terms.size() == 2 && c.terms.front().first->getName() == "i");
        assert(c.ifSignedLE.has_value() == StringRef(predicate).starts_with("slt"));
        ++overshoot;
      }
    }
    assert(conditional == expected);
    assert(distance == 1 && overshoot == 1);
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
           std::tuple{2u, false, 4u}, {8u, false, 112u},
           {9u, false, 0u}, {2u, true, 0u}}) {
    auto module = make(count, escape);
    auto eager = reachableCandidates(*module->getFunction("main"));
    assert(none_of(eager, [](const Candidate &c) { return c.terms.size() == 2; }));
    auto cs = reachableCandidates(*module->getFunction("main"), true);
    unsigned relations = 0;
    for (const Candidate &c : cs)
      if (c.terms.size() == 2 && isa<GlobalVariable>(c.terms[0].first) &&
          isa<GlobalVariable>(c.terms[1].first)) {
        ++relations;
        assert(c.allowed.front() == ConstantRange(APInt(32, 0), APInt(32, 3)));
      }
    assert(relations == expected);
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
    unsigned relations = 0;
    for (const auto &c : reachableCandidates(*module->getFunction("main"), true))
      if (c.terms.size() == 2 && isa<GlobalVariable>(c.terms[0].first) &&
          isa<GlobalVariable>(c.terms[1].first)) {
        assert(c.header->getName() == "flat");
        ++relations;
      }
    assert(relations == 4);
  }
}

int main() {
  nestedCellRelations();
  globalCellRelations();
  descriptionText();
  conditionalCounterBounds();
  // Joint path equalities are optional refinements, not eager obligations.
  auto conditional = parse(R"(
define i32 @main() {
entry:
  br label %head
head:
  %a = phi i32 [ 0, %entry ], [ %anext, %body ]
  %b = phi i32 [ 0, %entry ], [ %bnext, %body ]
  %i = phi i32 [ 0, %entry ], [ %inext, %body ]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %body, label %exit
body:
  %take = call i32 @__VERIFIER_nondet_uint()
  %which = icmp ne i32 %take, 0
  %aplus = add i32 %a, 1
  %bplus = add i32 %b, 1
  %anext = select i1 %which, i32 %aplus, i32 %a
  %bnext = select i1 %which, i32 %b, i32 %bplus
  %inext = add i32 %i, 1
  br label %head
exit:
  ret i32 0
}
)");
  auto &conditionalFunction = *conditional->getFunction("main");
  auto paths = pathEqualityCandidates(conditionalFunction);
  assert(paths.size() == 1);
  auto eager = described(reachableCandidates(conditionalFunction));
  auto retry = described(reachableCandidates(conditionalFunction, true));
  assert(llvm::none_of(eager, [&](const auto &c) { return c == paths.front().describe(); }));
  assert(llvm::is_contained(retry, paths.front().describe()));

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
         Strings{"@cell in [0,101)"});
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
  // have two independent symbolic starts. A mismatched increment is rejected.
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
  assert(described(differenceCandidates(*differences->getFunction("main"))) ==
         (Strings{"%x + -1*%y + -1*%a + %b in [0,1)"}));
  auto *bumpBlock = &*std::next(differences->getFunction("main")->begin(), 2);
  auto *yi = cast<BinaryOperator>(&*std::next(bumpBlock->begin()));
  yi->setOperand(1, ConstantInt::get(yi->getType(), 2));
  assert(differenceCandidates(*differences->getFunction("main")).empty());

  auto selects = parse(R"(
define i32 @main(i32 %a, i32 %b, i1 %choose, i1 %more) {
entry:
  br label %head
head:
  %x = phi i32 [ %a, %entry ], [ %xn, %head ]
  %y = phi i32 [ %b, %entry ], [ %yn, %head ]
  %xi = add i32 %x, 1
  %yi = add i32 %y, 1
  %xn = select i1 %choose, i32 %xi, i32 %x
  %yn = select i1 %choose, i32 %yi, i32 %y
  br i1 %more, label %head, label %exit
exit:
  ret i32 %xn
}
)");
  assert(differenceCandidates(*selects->getFunction("main")).size() == 1);
  auto *head = &*std::next(selects->getFunction("main")->begin());
  auto *selectIncrement = cast<BinaryOperator>(&*std::next(head->begin(), 3));
  selectIncrement->setOperand(1, ConstantInt::get(selectIncrement->getType(), 2));
  assert(differenceCandidates(*selects->getFunction("main")).empty());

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
