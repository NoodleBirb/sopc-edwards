#include "AST.h"
#include "ASTSOP.h"
#include "BorrowChecker.h"
#include "FrontEnd.h"
#include "SemanticAnalysis.h"
#include "SemanticError.h"
#include "TopFunction.h"
#include "TopInt.h"
#include "TopSequence.h"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

namespace {
struct Checked {
  std::shared_ptr<ASTProgram> ast;
  std::shared_ptr<SemanticAnalysis> analysis;
};
Checked analyze(const std::string &source) {
  std::istringstream in(source);
  auto ast = FrontEnd::parse(in);
  auto analysis = SemanticAnalysis::analyze(ast.get());
  return {ast, analysis};
}
std::string program(const std::string &body, const std::string &helpers = "") {
  return "f(i){return i;} inc(x){return x+1;} " + helpers +
         " main(){var s,t,x; " + body + " return 0;}";
}
std::string type(Checked &checked, const std::string &name) {
  auto *symbols = checked.analysis->getSymbolTable();
  auto *decl = symbols->getLocal(name, symbols->getFunction("main"));
  REQUIRE(decl);
  auto text =
      checked.analysis->getTypeResults()->getInferredType(decl)->toString();
  text.erase(std::remove_if(text.begin(), text.end(),
                            [](unsigned char c) { return std::isspace(c); }),
             text.end());
  return text;
}
} // namespace
TEST_CASE("D5 T22 Generate length typing", "[D5][T22]") {
  for (auto expression :
       {"generate(3)", "generate(0)", "generate(3,f)", "generate(-1,f)"})
    CHECK_NOTHROW(analyze(program(std::string("s=") + expression + ";")));
  for (auto expression :
       {"generate([3])", "generate(f)", "generate([3],f)", "generate(f,f)"})
    CHECK_THROWS_AS(analyze(program(std::string("s=") + expression + ";")),
                    SemanticError);
}
TEST_CASE("D5 T23 Generate callback typing", "[D5][T23]") {
  CHECK_NOTHROW(analyze(program("s=generate(3,f);")));
  for (auto expression :
       {"generate(3,5)", "generate(3,[1])", "generate(3,(a,b)=>a+b)",
        "generate(3,(p)=>#p)", "generate(3,zero)"})
    CHECK_THROWS_AS(analyze(program(std::string("s=") + expression + ";",
                                    "zero(){return 0;}")),
                    SemanticError);
}
TEST_CASE("D5 T24 concrete Copy and Own generated types", "[D5][T24]") {
  for (auto entry : {std::pair{"generate(3)", "Seq(int)"},
                     std::pair{"generate(3,(i)=>i+1)", "Seq(int)"},
                     std::pair{"generate(3,(i)=>[i])", "Seq(Seq(int))"},
                     std::pair{"generate(3,(i)=>alloc i)", "Seq(own&int)"}}) {
    DYNAMIC_SECTION(entry.first) {
      auto checked = analyze(program(std::string("s=") + entry.first + ";"));
      CHECK(type(checked, "s") == entry.second);
    }
  }
  auto checked = analyze(program("s=generate(3,(i)=>inc);"));
  CHECK(type(checked, "s").find("Seq((int)->int)") != std::string::npos);
  CHECK_THROWS_AS(analyze(program("s=generate(3,(i)=>&i);")), SemanticError);
  CHECK_NOTHROW(analyze("type Box=Full(value); main(){var "
                        "s;s=generate(3,(i)=>Full(i));return #s;}"));
}
TEST_CASE("D5 T25 Map source typing", "[D5][T25]") {
  CHECK_NOTHROW(analyze(program("s=[1,2];t=map(&s,f);")));
  for (auto source : {"5", "f", "s", "&x"})
    CHECK_THROWS_AS(
        analyze(program(std::string("s=[1,2];x=3;t=map(") + source + ",f);")),
        SemanticError);
}
TEST_CASE("D5 T26 Map callback typing and result preservation", "[D5][T26]") {
  auto checked = analyze(program("s=[1,2];t=map(&s,inc);"));
  CHECK(type(checked, "t") == "Seq(int)");
  for (auto callback :
       {"5", "[1]", "(x,y)=>x+y", "(p)=>#p", "(x)=>alloc x", "zero"})
    CHECK_THROWS_AS(
        analyze(program(std::string("s=[1,2];t=map(&s,") + callback + ");",
                        "zero(){return 0;}")),
        SemanticError);
}
TEST_CASE("D5 T27 Map only permits Copy elements", "[D5][T27]") {
  CHECK_NOTHROW(analyze(program("s=[inc,inc];t=map(&s,(g)=>g);")));
  for (auto source : {"[[1],[2]]", "[alloc 1,alloc 2]"})
    CHECK_THROWS_AS(
        analyze(program(std::string("s=") + source + ";t=map(&s,f);")),
        SemanticError);
}
TEST_CASE("D5 T28 generic Map Copy requirement propagates through calls",
          "[D5][T28]") {
  std::string helpers =
      "transform(p,g){return map(p,g);} relay(p,g){return transform(p,g);}";
  CHECK_NOTHROW(analyze(program("s=[1,2];t=relay(&s,f);", helpers)));
  CHECK_NOTHROW(analyze(program("s=[inc,inc];t=relay(&s,(g)=>g);", helpers)));
  CHECK_THROWS_AS(analyze(program("s=[[1],[2]];t=relay(&s,f);", helpers)),
                  SemanticError);
}
TEST_CASE("D5 T29 unresolved generation is rejected even when empty",
          "[D5][T29]") {
  for (auto length : {"0", "3"})
    CHECK_THROWS_AS(
        analyze(program(std::string("s=generate(") + length + ",(i)=>[]);")),
        SemanticError);
  CHECK_NOTHROW(analyze(program("s=generate(0,f);")));
  CHECK_NOTHROW(analyze(program("s=generate(0,(i)=>[i]);")));
}
TEST_CASE("D5 T30 named owners moves overwrites and branch joins",
          "[D5][T30]") {
  auto checked = analyze(program("s=generate(3);t=s;"));
  auto *symbols = checked.analysis->getSymbolTable();
  auto *scope = symbols->getFunction("main");
  CHECK(checked.analysis->getOwnershipClassifier()->classify(
            symbols->getLocal("s", scope)) == OwnershipClass::Own);
  std::vector<std::string> owners;
  for (auto &a : checked.analysis->getDestructionPlan()->getActions())
    if (a->owner && a->kind == CleanupAction::Kind::Destroy)
      owners.push_back(a->owner->getName());
  CHECK(owners == std::vector<std::string>{"t"});
  CHECK_THROWS_AS(analyze(program("s=generate(3);t=s;x=#s;")), SemanticError);
  CHECK_THROWS_AS(analyze(program("s=generate(3);s=generate(4);")),
                  SemanticError);
  CHECK_THROWS_AS(analyze(program("s=generate(3);if(1){t=s;}")), SemanticError);
  CHECK_NOTHROW(analyze(
      program("s=make();x=#s;", "make(){return generate(3,(i)=>[i]);}")));
}
TEST_CASE("D5 T31 unnamed cleanup and ownership transfers", "[D5][T31]") {
  auto checked =
      analyze(program("s=[1,2];x=#generate(3,(i)=>[i]) + #map(&s,inc);"));
  int generated = 0, mapped = 0;
  for (auto &a : checked.analysis->getDestructionPlan()->getActions()) {
    if (!a->temporary || a->kind != CleanupAction::Kind::Destroy)
      continue;
    if (dynamic_cast<ASTGenerateExpr *>(a->temporary))
      ++generated;
    if (dynamic_cast<ASTMapExpr *>(a->temporary))
      ++mapped;
    CHECK(dynamic_cast<ASTLengthExpr *>(a->point));
  }
  CHECK(generated == 1);
  CHECK(mapped == 1);
  checked = analyze(program("s=generate(3,(i)=>[i]);"));
  int transfers = 0;
  for (auto &a : checked.analysis->getDestructionPlan()->getActions())
    if (dynamic_cast<ASTGenerateExpr *>(a->temporary)) {
      CHECK(a->kind == CleanupAction::Kind::Transfer);
      ++transfers;
    }
  CHECK(transfers == 1);
}
TEST_CASE("D5 T32 source borrow protects callback expression", "[D5][T32]") {
  CHECK_THROWS_AS(
      analyze(program("s=[1,2];t=map(&s,take(s));", "take(q){return (x)=>x;}")),
      SemanticError);
  CHECK_NOTHROW(analyze(program("s=[1,2];t=map(&s,inc);x=#s;")));
}
TEST_CASE("D5 T33 semantic inspection facts", "[D5][T33]") {
  auto checked =
      analyze(program("s=generate(3,(i)=>[i]);t=[1,2];x=#map(&t,inc);"));
  CHECK(type(checked, "s") == "Seq(Seq(int))");
  std::ostringstream plan;
  checked.analysis->getDestructionPlan()->print(plan);
  CHECK(plan.str().find("sequence elements (Own)") != std::string::npos);
  CHECK(plan.str().find("temporary map(") != std::string::npos);
  const auto &borrows = BorrowChecker::getLastTrace();
  REQUIRE_FALSE(borrows.empty());
  CHECK(std::all_of(borrows.begin(), borrows.end(),
                    [](const auto &b) { return b.approved; }));
  const auto &origins = BorrowChecker::getLastProvenance();
  REQUIRE_FALSE(origins.empty());
  CHECK(std::any_of(origins.begin(), origins.end(), [](const auto &b) {
    return b.callee == "map" && b.expression == "&t";
  }));
}
TEST_CASE("D5 T34 implicit callbacks are ordinary call sites", "[D5][T34]") {
  auto checked = analyze(program("s=generate(3,inc);t=map(&s,f);"));
  auto *calls = checked.analysis->getCallGraph();
  CHECK(calls->existEdge("main", "inc"));
  CHECK(calls->existEdge("main", "f"));
  int implicit = 0;
  for (const auto &record : calls->getConstraintRecords()) {
    if (record.callerName != "main")
      continue;
    CHECK(record.targets.size() == 1);
    CHECK(checked.analysis->getFunctionEffectSummaries()->callEffect(
        record.call));
    ++implicit;
  }
  CHECK(implicit == 2);
}
TEST_CASE("D5 T35 storage overflow is a runtime issue", "[D5][T35]") {
  CHECK_NOTHROW(analyze(program("s=generate(2305843009213693952);")));
  CHECK_NOTHROW(analyze(program("s=generate(2305843009213693952,f);")));
}
