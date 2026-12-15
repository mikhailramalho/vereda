// Check the entry binding independently of the induction prover's proposals.
#undef NDEBUG
#include "analysis/candidates.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace llvm;
using namespace vereda::analysis;

int main() {
  LLVMContext context;
  SMDiagnostic diagnostic;
  const std::string prefix = R"(
declare void @__vereda_marker(i1)
define void @f(i32 %n) !dbg !4 {
entry:
  #dbg_value(i32 0, !8, !DIExpression(), !9)
  #dbg_value(i32 %n, !8, !DIExpression(), !9)
  br label %head
head:
  %x = phi i32 [ %n, %entry ], [ %next, %head ]
)";
  const std::string binding = "  #dbg_value(i32 %x, !8, !DIExpression(), !9)\n";
  const std::string salvage =
      "  #dbg_value(i32 %x, !8, !DIExpression(DW_OP_plus_uconst, 2, DW_OP_stack_value), !9)\n";
  const std::string suffix = R"(
  %test = icmp eq i32 %x, 0
  %next = add i32 %x, 2
  %more = icmp ult i32 %next, 20
  br i1 %more, label %head, label %exit, !llvm.loop !10
exit:
  ret void
}
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "test.c", directory: "/")
!2 = !DIBasicType(name: "unsigned", size: 32, encoding: DW_ATE_unsigned)
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 1, type: !5, scopeLine: 1, spFlags: DISPFlagDefinition, unit: !0)
!5 = !DISubroutineType(types: !6)
!6 = !{null}
!8 = !DILocalVariable(name: "x", scope: !4, file: !1, line: 2, type: !2)
!9 = !DILocation(line: 3, column: 3, scope: !4)
!10 = distinct !{!10, !9}
)";
  auto parse = [&](const std::string &records, bool marker) {
    auto text = prefix + records + suffix;
    if (marker)
      text.insert(text.find("  %next"), "  call void @__vereda_marker(i1 %test)\n");
    auto module = parseAssemblyString(text, diagnostic, context);
    assert(module);
    return module;
  };
  const std::string updates[] = {binding, binding + salvage,
      binding + "  #dbg_value(i32 7, !8, !DIExpression(), !9)\n"};
  for (const auto &copyRecords : updates) {
    auto marked = parse(copyRecords, true);
    for (const auto &records : updates) {
      auto program = parse(records, false);
      std::vector<Candidate> candidates;
      assert(witnessCandidate(*program, *marked, "test", candidates).empty());
      assert(candidates.size() == 1);
      auto &inputs = candidates.front().witness->inputs;
      assert(inputs.size() == 1);
      auto *phi = dyn_cast<PHINode>(inputs.front().second);
      assert(phi && phi->getParent() == candidates.front().header);
    }
  }
  // An unavailable entry record must mask the dominating initializer.
  // A later plain record cannot retroactively identify the entry value.
  for (auto records : {std::string(), salvage, salvage + binding}) {
    for (bool missingInCopy : {false, true}) {
      auto program = parse(missingInCopy ? binding : records, false);
      auto marked = parse(missingInCopy ? records : binding, true);
      std::vector<Candidate> candidates;
      assert(!witnessCandidate(*program, *marked, "test", candidates).empty());
      assert(candidates.empty());
    }
  }
}
