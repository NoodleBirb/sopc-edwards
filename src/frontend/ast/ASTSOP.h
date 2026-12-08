#pragma once
#include "ASTVisitor.h"

// Detect SOP constructs for phase-specific preparation and analysis.
inline bool containsSOP(ASTNode *root) {
  class Detector : public ASTVisitor {
  public:
    bool found = false;
    bool visit(ASTGenerateExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTMapExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTSequenceExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTSliceExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTIndexExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTLengthExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTLambdaExpr *) override {
      found = true;
      return false;
    }
    bool visit(ASTRange *) override {
      found = true;
      return false;
    }
    bool visit(ASTForStmt *) override {
      found = true;
      return false;
    }
  } detector;
  root->accept(&detector);
  return detector.found;
}

// Semantic identity of an explicit or implicit callback call. This does not
// change source AST traversal or insert a runtime call into the source tree.
inline ASTFunAppExpr *analysisCall(ASTNode *node) {
  if (auto *generate = dynamic_cast<ASTGenerateExpr *>(node))
    return generate->getAnalysisCall();
  if (auto *map = dynamic_cast<ASTMapExpr *>(node))
    return map->getAnalysisCall();
  return dynamic_cast<ASTFunAppExpr *>(node);
}
