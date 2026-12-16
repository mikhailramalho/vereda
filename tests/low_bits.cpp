#undef NDEBUG
#include "ir/low_bits.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace llvm;

int main() {
  for (unsigned variant : {0, 1, 2}) {
    LLVMContext context;
    SMDiagnostic error;
    std::string ir = R"(
      define void @test(i8 %x, i1 %more) {
      entry:
        %negative = sext i8 -128 to i16
        %partial = zext i8 4 to i16
        %zero = trunc i16 256 to i8
        %signed = sext i8 %zero to i16
        %unsigned = zext i8 %zero to i16
        %short = trunc i16 %negative to i4
        %dynamic = shl i8 4, %x
        %invalid = shl i8 4, 8
        %unknown = or i8 %x, 4
        %bad = add i8 undef, 2
        %poisoned = sub i8 poison, 2
        %mask = and i8 %x, 3
        br label %outer
      outer:
        %a = phi i8 [ENTRY, %entry], [%next, %exit]
        br label %inner
      inner:
        %b = phi i8 [%a, %outer], [%step, %body]
        %shared = shl i8 %b, 1
        %left = or i8 %shared, 3
        %right = or i8 %mask, %shared
        br i1 %more, label %body, label %exit
      body:
        %step = add i8 %b, 2
        br label %inner
      exit:
        %next = add i8 %b, STEP
        br i1 %more, label %outer, label %done
      done:
        ret void
      }
    )";
    ir.replace(ir.find("ENTRY"), 5, variant == 1 ? "1" : "-4");
    ir.replace(ir.find("STEP"), 4, variant == 2 ? "1" : "2");
    auto module = parseAssemblyString(ir, error, context);
    assert(module);
    Function &f = *module->getFunction("test");
    auto value = [&](StringRef name) { return f.getValueSymbolTable()->lookup(name); };
    vereda::ir::LowBits facts(f);
    assert(facts.zeros(value("negative")) == 7);
    assert(facts.zeros(value("partial")) == 2);
    assert(facts.zeros(value("zero")) == 8);
    assert(facts.zeros(value("short")) == 4);
    for (auto name : {"signed", "unsigned"})
      assert(facts.zeros(value(name)) == 16);
    for (auto name : {"dynamic", "invalid", "unknown", "bad", "poisoned"})
      assert(value(name) && !facts.zeros(value(name)));
    for (auto name : {"a", "b", "step", "next"})
      assert(facts.zeros(value(name)) == unsigned(!variant));
    assert(facts.zeros(value("shared")) == (variant ? 1u : 2u));
    vereda::ir::inferDisjoint(f);
    for (auto name : {"left", "right"})
      assert(cast<PossiblyDisjointInst>(value(name))->isDisjoint() == !variant);
  }
}
