// Distinct cells are refused by analysis, before any walker can run.
#undef NDEBUG
#include "analysis/loops.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

int main() {
  for (bool distinct : {false, true}) {
    llvm::LLVMContext context;
    llvm::SMDiagnostic error;
    std::string ir = R"(
      @a = global [8 x {i32, i32}] zeroinitializer
      define void @init() {
      entry:
        br label %head
      head:
        %i = phi i64 [0, %entry], [%next, %body]
        %more = icmp ult i64 %i, 8
        br i1 %more, label %body, label %exit
      body:
        %p = getelementptr [8 x {i32, i32}], ptr @a, i64 0, i64 %i, i32 0
        %q = getelementptr [8 x {i32, i32}], ptr @a, i64 0, i64 %i, i32 FIELD
        store i32 11, ptr %p
        store i32 22, ptr %q
        %next = add nuw i64 %i, 1
        br label %head
      exit:
        ret void
      }
    )";
    ir.replace(ir.find("FIELD"), 5, distinct ? "1" : "0");
    auto module = llvm::parseAssemblyString(ir, error, context);
    assert(module);
    auto &function = *module->getFunction("init");
    llvm::DominatorTree dt(function);
    llvm::LoopInfo li(dt);
    llvm::TargetLibraryInfoImpl library(llvm::Triple("x86_64-unknown-linux-gnu"));
    vereda::analysis::Loops loops(function, dt, li, library,
                                  {true, true, "reach_error", true}, false);
    assert(!li.empty());
    auto *summary = loops.summary(*li.begin());
    assert(bool(summary) == !distinct);
    // Repeated writes to one cell still use the full dynamic proof.
    if (summary)
      assert(summary->proveFrame);
  }
}
