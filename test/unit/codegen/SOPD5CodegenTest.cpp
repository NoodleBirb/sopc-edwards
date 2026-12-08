#include "CodeGenerator.h"
#include "FrontEnd.h"
#include "Optimizer.h"
#include "SemanticAnalysis.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Verifier.h"
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <set>
#include <sstream>

namespace {
std::shared_ptr<llvm::Module> compile(const std::string &source) {
  std::istringstream in(source);
  auto ast = FrontEnd::parse(in);
  auto analysis = SemanticAnalysis::analyze(ast.get());
  return CodeGenerator::generate(ast.get(), analysis.get(), "d5-ir");
}
bool dependsOn(llvm::Value *value, llvm::Value *target) {
  std::set<llvm::Value *> seen;
  std::function<bool(llvm::Value *)> visit = [&](llvm::Value *v) {
    if (v == target)
      return true;
    if (!seen.insert(v).second)
      return false;
    if (auto *u = llvm::dyn_cast<llvm::User>(v))
      for (auto &operand : u->operands())
        if (visit(operand.get()))
          return true;
    return false;
  };
  return visit(value);
}
} // namespace
TEST_CASE("D5 T41 construction stores before publication and cleanup",
          "[D5][T41]") {
  for (bool mapped : {false, true}) {
    DYNAMIC_SECTION((mapped ? "map" : "owned generation")) {
      auto module = compile(mapped ? "probe(p){return #map(p,(x)=>x+1);} "
                                     "main(){var s;s=[1,2];return probe(&s);}"
                                   : "probe(n){return #generate(n,(i)=>[i]);} "
                                     "main(){return probe(3);}");
      REQUIRE_FALSE(llvm::verifyModule(*module));
      auto *function = module->getFunction("probe");
      REQUIRE(function);
      llvm::BasicBlock *header = nullptr, *body = nullptr, *done = nullptr;
      llvm::CallInst *allocation = nullptr, *callback = nullptr;
      llvm::PtrToIntInst *published = nullptr;
      for (auto &block : *function) {
        if (block.getName() == "construct.header")
          header = &block;
        if (block.getName() == "construct.element")
          body = &block;
        if (block.getName() == "construct.done")
          done = &block;
        for (auto &instruction : block) {
          if (auto *call = llvm::dyn_cast<llvm::CallInst>(&instruction)) {
            if (call->getCalledFunction() &&
                call->getCalledFunction()->getName() == "calloc")
              allocation = call;
            if (!call->getCalledFunction())
              callback = call;
          }
          if (auto *cast = llvm::dyn_cast<llvm::PtrToIntInst>(&instruction))
            if (cast->getName() == "constructed.sequence")
              published = cast;
        }
      }
      REQUIRE(header);
      REQUIRE(body);
      REQUIRE(done);
      REQUIRE(allocation);
      REQUIRE(callback);
      REQUIRE(published);
      CHECK(published->getParent() == done);
      CHECK(callback->getParent() == body);
      CHECK_FALSE(dependsOn(callback->getArgOperand(0), allocation));
      auto *branch = llvm::dyn_cast<llvm::BranchInst>(header->getTerminator());
      REQUIRE(branch);
      REQUIRE(branch->isConditional());
      CHECK(branch->getSuccessor(0) == body);
      CHECK(branch->getSuccessor(1) == done);
      auto *back = llvm::dyn_cast<llvm::BranchInst>(body->getTerminator());
      REQUIRE(back);
      CHECK(back->getSuccessor(0) == header);
      bool storesResult = false;
      for (auto &instruction : *body)
        if (auto *store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
          if (store->getValueOperand() == callback &&
              dependsOn(store->getPointerOperand(), allocation))
            storesResult = true;
      CHECK(storesResult);
      llvm::DominatorTree dominance(*function);
      bool readsCompletedResult = false, destroysCompletedResult = false;
      for (auto &instruction : llvm::instructions(function)) {
        if (auto *load = llvm::dyn_cast<llvm::LoadInst>(&instruction))
          if (dependsOn(load->getPointerOperand(), allocation)) {
            CHECK(dominance.dominates(done, load->getParent()));
            readsCompletedResult = true;
          }
        if (auto *call = llvm::dyn_cast<llvm::CallInst>(&instruction))
          if (auto *callee = call->getCalledFunction())
            if (callee->getName().starts_with("_top_destroy_sequence")) {
              CHECK(dominance.dominates(done, call->getParent()));
              destroysCompletedResult = true;
            }
      }
      CHECK(readsCompletedResult);
      CHECK(destroysCompletedResult);
    }
  }
}
TEST_CASE("D5 T47 sanitizer instruments construction in both modes",
          "[D5][T47]") {
  for (bool optimize : {false, true}) {
    auto module =
        compile("main(n){var s,t;s=generate(n,(i)=>[i]);t=generate(n);return "
                "#s+#map(&t,(x)=>x+1);}");
    if (optimize)
      Optimizer::optimize(module.get(), true);
    else
      Optimizer::instrumentAddressSanitizer(module.get());
    REQUIRE_FALSE(llvm::verifyModule(*module));
    bool reads = false, writes = false;
    for (auto &function : *module)
      for (auto &instruction : llvm::instructions(function))
        if (auto *call = llvm::dyn_cast<llvm::CallInst>(&instruction))
          if (auto *callee = call->getCalledFunction()) {
            reads |= callee->getName().starts_with("__asan_") &&
                     callee->getName().contains("load");
            writes |= callee->getName().starts_with("__asan_") &&
                      callee->getName().contains("store");
          }
    CHECK(reads);
    CHECK(writes);
  }
}
