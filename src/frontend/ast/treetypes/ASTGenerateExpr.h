#pragma once
#include "ASTExpr.h"
#include "ASTFunAppExpr.h"

// Source children remain exactly the operands written by the programmer.
// The private analysis call lets existing call-target/type/effect analysis
// describe the implicit callback without adding synthetic source children.
class ASTGenerateExpr : public ASTExpr {
  std::shared_ptr<ASTExpr> First;
  std::shared_ptr<ASTExpr> Function;
  std::shared_ptr<ASTFunAppExpr> AnalysisCall;
  void prepareAnalysisCall();

public:
  ASTGenerateExpr(std::shared_ptr<ASTExpr> first,
                  std::shared_ptr<ASTExpr> function = nullptr)
      : First(std::move(first)), Function(std::move(function)) {
    assert(First);
    prepareAnalysisCall();
  }
  ASTExpr *getLength() const { return First.get(); }
  ASTExpr *getFunction() const { return Function.get(); }
  ASTFunAppExpr *getAnalysisCall() const { return AnalysisCall.get(); }
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  void accept(ASTVisitor *visitor) override;
  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    if (astReplaceSlot(First, oldChild, newChild) ||
        astReplaceSlot(Function, oldChild, newChild)) {
      prepareAnalysisCall();
      return true;
    }
    return false;
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
