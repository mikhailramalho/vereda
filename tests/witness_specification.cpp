// No-overflow deliberately omits annotations; the default exporter retains them.
#undef NDEBUG
#include "witness/witness.h"
#include <cassert>

int main(int argc, char **argv) {
  assert(argc == 2);
  vereda::witness::WitnessModuleInfo info;
  info.inputFiles.emplace_back(argv[1], argv[1]);
  vereda::witness::LoopInvariant invariant{{argv[1], 18, 3, "main"}, "s == 0ULL"};
  for (unsigned width : {32u, 64u}) {
    info.pointerBitWidth = width;
    std::string text;
    llvm::raw_string_ostream output(text);
    llvm::cantFail(vereda::witness::correctnessWitness(
        info, "main", output, {invariant}, "CHECK( init(main()), LTL(G ! overflow) )", false));
    output.flush();
    assert(text.find("LTL(G ! overflow)") != std::string::npos);
    assert(text.find("content: []") != std::string::npos);
    assert(text.find("s == 0ULL") == std::string::npos);
    text.clear();
    llvm::cantFail(vereda::witness::correctnessWitness(info, "main", output, {invariant}, "CHECK( init(main()), LTL(G ! call(reach_error())) )"));
    output.flush();
    assert(text.find("LTL(G ! call(reach_error()))") != std::string::npos);
    assert(text.find("value: \"s == 0ULL\"") != std::string::npos);
    assert(text.find("content: []") == std::string::npos);
  }
}
