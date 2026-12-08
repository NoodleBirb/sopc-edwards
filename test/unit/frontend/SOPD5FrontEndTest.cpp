#include "AST.h"
#include "ASTVisitor.h"
#include "BorrowChecker.h"
#include "CheckAssignable.h"
#include "FrontEnd.h"
#include "ParseError.h"
#include "PrepareLambdas.h"
#include "SemanticError.h"
#include "SymbolTable.h"
#include <TOPLexer.h>
#include <TOPParser.h>
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <set>
#include <sstream>

namespace {
std::string program(const std::string &statement) {
  return "f(i) { return i; } main() { var s, x; " + statement + " return 0; }";
}
std::shared_ptr<ASTProgram> parse(const std::string &source) {
  std::istringstream in(source);
  return FrontEnd::parse(in);
}
bool parses(const std::string &source) {
  try {
    std::istringstream in(source);
    (void)FrontEnd::parseSyntax(in);
    return true;
  } catch (const ParseError &) {
    return false;
  }
}
template <class T> T *find(ASTNode *root) {
  if (auto *node = dynamic_cast<T *>(root))
    return node;
  for (auto &child : root->getChildren())
    if (auto *node = find<T>(child.get()))
      return node;
  return nullptr;
}
template <class T> T *context(antlr4::tree::ParseTree *root) {
  if (auto *node = dynamic_cast<T *>(root))
    return node;
  for (auto *child : root->children)
    if (auto *node = context<T>(child))
      return node;
  return nullptr;
}
void tree(const std::string &source,
          const std::function<void(antlr4::tree::ParseTree *)> &check) {
  antlr4::ANTLRInputStream input(source);
  TOPLexer lexer(&input);
  antlr4::CommonTokenStream tokens(&lexer);
  TOPParser parser(&tokens);
  auto *root = parser.program();
  REQUIRE(parser.getNumberOfSyntaxErrors() == 0);
  check(root);
}
std::string print(ASTProgram *root) {
  std::ostringstream out;
  FrontEnd::prettyprint(root, out);
  return out.str();
}
void weed(const std::string &statement) {
  auto ast = parse(program(statement));
  CheckAssignable::check(ast.get());
}
} // namespace

TEST_CASE("D5 T1 parse constructs are keywords", "[D5][T1]") {
  for (auto expression : {"generate(5)", "generate(5, f)", "map(&s, f)"}) {
    DYNAMIC_SECTION(expression) {
      tree(program(std::string("x = ") + expression + ";"), [&](auto *root) {
        if (std::string(expression).find("generate") == 0)
          REQUIRE(context<TOPParser::GenerateExprContext>(root));
        else
          REQUIRE(context<TOPParser::MapExprContext>(root));
        CHECK(context<TOPParser::FunAppExprContext>(root) == nullptr);
      });
    }
  }
}
TEST_CASE("D5 T2 Generate argument limits", "[D5][T2]") {
  CHECK(parses(program("x = generate(5);")));
  CHECK(parses(program("x = generate(5, f);")));
  CHECK_FALSE(parses(program("x = generate();")));
  CHECK_FALSE(parses(program("x = generate(5, f, 3);")));
}
TEST_CASE("D5 T3 Map argument limits", "[D5][T3]") {
  CHECK(parses(program("x = map(&s, f);")));
  for (auto value : {"map()", "map(&s)", "map(&s, f, 3)"})
    CHECK_FALSE(parses(program(std::string("x = ") + value + ";")));
}
TEST_CASE("D5 T4 T5 T6 T7 postfix parse grouping", "[D5][T4][T5][T6][T7]") {
  for (bool generate : {true, false})
    for (bool slice : {true, false}) {
      std::string expression = generate ? "generate(5, f)" : "map(&s, f)";
      expression += slice ? "[1:3]" : "[3]";
      DYNAMIC_SECTION(expression) {
        tree(program("x = " + expression + ";"), [&](auto *root) {
          TOPParser::ExprContext *operand = nullptr;
          if (slice) {
            auto *node = context<TOPParser::SliceExprContext>(root);
            REQUIRE(node);
            operand = node->expr(0);
          } else {
            auto *node = context<TOPParser::IndexExprContext>(root);
            REQUIRE(node);
            operand = node->expr(0);
          }
          if (generate)
            CHECK(dynamic_cast<TOPParser::GenerateExprContext *>(operand));
          else
            CHECK(dynamic_cast<TOPParser::MapExprContext *>(operand));
        });
      }
    }
}
TEST_CASE("D5 T8 T9 syntax defers semantic and weeding errors",
          "[D5][T8][T9]") {
  for (auto statement :
       {"x = generate([3], 5);", "x = map(5, [42]);", "generate(3) = 0;",
        "generate(3, f) = 0;", "map(&s, f) = 0;", "x = &generate(3);",
        "x = &generate(3, f);", "x = &map(&s, f);"})
    CHECK(parses(program(statement)));
}
TEST_CASE("D5 T10 punctuation", "[D5][T10]") {
  CHECK_FALSE(parses(program("x = generate(5 f);")));
  CHECK_FALSE(parses(program("x = map(&s f);")));
  CHECK(parses(program("x = generate(5);")));
}
TEST_CASE("D5 T11 statement semicolons", "[D5][T11]") {
  for (auto expression : {"generate(3)", "generate(3, f)", "map(&s, f)"}) {
    auto assignment = std::string("x = ") + expression;
    CHECK(parses(program(assignment + ";")));
    CHECK_FALSE(parses(program(assignment)));
    CHECK(parses("main() { return " + std::string(expression) + "; }"));
    CHECK_FALSE(parses("main() { return " + std::string(expression) + " }"));
  }
}
TEST_CASE("D5 T12 AST fields locations and replacement", "[D5][T12]") {
  auto ast = parse("main() {\n var s;\n s = generate(5);\n return 0; }");
  auto *generate = find<ASTGenerateExpr>(ast.get());
  REQUIRE(generate);
  CHECK(generate->getLine() == 3);
  CHECK(generate->getColumn() == 5);
  CHECK(generate->getFunction() == nullptr);
  REQUIRE(generate->getChildren().size() == 1);
  CHECK(generate->getChildren()[0].get() == generate->getLength());
  auto replacement = std::make_shared<ASTNumberExpr>(7);
  CHECK(generate->replaceChild(generate->getLength(), replacement));
  CHECK(generate->getLength() == replacement.get());
  ast = parse(program("x = generate(5, f);"));
  generate = find<ASTGenerateExpr>(ast.get());
  REQUIRE(generate);
  REQUIRE(generate->getChildren().size() == 2);
  CHECK(generate->getChildren()[0].get() == generate->getLength());
  CHECK(generate->getChildren()[1].get() == generate->getFunction());
  ast = parse("main() {\n var s, x;\n x = map(&s, f);\n return 0; }");
  auto *map = find<ASTMapExpr>(ast.get());
  REQUIRE(map);
  CHECK(map->getLine() == 3);
  CHECK(map->getColumn() == 5);
  REQUIRE(map->getChildren().size() == 2);
  CHECK(map->getChildren()[0].get() == map->getSequence());
  CHECK(map->getChildren()[1].get() == map->getFunction());
}
TEST_CASE("D5 T13 source traversal omits implicit analysis nodes",
          "[D5][T13]") {
  struct Visitor : ASTVisitor {
    std::vector<std::string> order;
    void endVisit(ASTNumberExpr *n) override {
      order.push_back(std::to_string(n->getValue()));
    }
    void endVisit(ASTVariableExpr *n) override {
      order.push_back(n->getName());
    }
    void endVisit(ASTGenerateExpr *) override { order.push_back("Generate"); }
    void endVisit(ASTMapExpr *) override { order.push_back("Map"); }
  };
  for (bool callback : {false, true}) {
    auto ast =
        parse(program(callback ? "x = generate(5, f);" : "x = generate(5);"));
    Visitor visitor;
    find<ASTGenerateExpr>(ast.get())->accept(&visitor);
    CHECK(visitor.order == (callback
                                ? std::vector<std::string>{"5", "f", "Generate"}
                                : std::vector<std::string>{"5", "Generate"}));
  }
  auto ast = parse(program("x = map(&s, f);"));
  Visitor visitor;
  find<ASTMapExpr>(ast.get())->accept(&visitor);
  CHECK(visitor.order == std::vector<std::string>{"s", "f", "Map"});
}
TEST_CASE("D5 T14 existing AST forms compose with new nodes", "[D5][T14]") {
  auto ast = parse(program("x = [generate(3), generate(4, f)[:2]];"));
  REQUIRE(find<ASTSequenceExpr>(ast.get()));
  REQUIRE(find<ASTSliceExpr>(ast.get()));
  REQUIRE(find<ASTGenerateExpr>(ast.get()));
}
TEST_CASE("D5 T15 T16 formatting and round trip", "[D5][T15][T16]") {
  auto ast = parse(program(
      "s = generate(3); x = generate(2+3, (i)=>i*i)[0]; x = map(&s, f)[1];"));
  auto first = print(ast.get());
  auto rebuilt = parse(first);
  auto second = print(rebuilt.get());
  CHECK(first == second);
  CHECK(first.find("s = generate(3);") != std::string::npos);
  CHECK(first.find("generate((2 + 3), (i) => (i * i))[0];") !=
        std::string::npos);
  CHECK(first.find("map(&s, f)[1];") != std::string::npos);
  CHECK(first.find(";;") == std::string::npos);
  CHECK(find<ASTGenerateExpr>(rebuilt.get())->getFunction() == nullptr);
  for (auto expression : {"generate(3)", "generate(3, f)", "map(&s, f)"}) {
    auto returned = parse("main() { return " + std::string(expression) + "; }");
    CHECK(
        print(returned.get()).find("return " + std::string(expression) + ";") !=
        std::string::npos);
  }
}
TEST_CASE("D5 T17 T18 weeding with accepted counterparts", "[D5][T17][T18]") {
  for (auto expression : {"generate(3)", "generate(3, f)", "map(&s, f)"}) {
    CHECK_THROWS_AS(weed(std::string(expression) + " = 0;"), SemanticError);
    CHECK_THROWS_AS(weed("x = &" + std::string(expression) + ";"),
                    SemanticError);
    CHECK_NOTHROW(weed("x = " + std::string(expression) + ";"));
  }
  CHECK_NOTHROW(weed("s = generate(3); x = map(&s, f);"));
}
TEST_CASE("D5 T19 scopes in operands and lambdas", "[D5][T19]") {
  auto check = [](const std::string &body) {
    auto ast = parse(program(body));
    prepareLambdas(ast.get());
    (void)SymbolTable::build(ast.get());
  };
  CHECK_NOTHROW(check("x = generate(3, (i)=>i+1);"));
  CHECK_THROWS_AS(check("x = generate(missing, f);"), SemanticError);
  CHECK_THROWS_AS(check("x = generate(3, (i)=>missing);"), SemanticError);
  CHECK_THROWS_AS(check("s = 1; x = generate(3, (i)=>i+s);"), SemanticError);
}
TEST_CASE("D5 T20 AST building defers typing", "[D5][T20]") {
  for (auto body : {"x = generate([3], 5);", "x = map(5, [42]);"}) {
    auto ast = parse(program(body));
    CHECK_NOTHROW(CheckAssignable::check(ast.get()));
    CHECK_NOTHROW(SymbolTable::build(ast.get()));
  }
}
TEST_CASE("D5 T21 AST inspection layout", "[D5][T21]") {
  auto ast =
      parse(program("s = generate(3); x = generate(3, f); x = map(&s, f);"));
  std::ostringstream out;
  FrontEnd::astVisualize(ast, out, "ascii");
  for (auto label : {"Generate", "Map", "len:", "seq:", "func:"})
    CHECK(out.str().find(label) != std::string::npos);
}
