#ifndef AST_H
#define AST_H

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <cmath>

struct Value {
    enum Type { VAL_INT, VAL_DOUBLE, VAL_BOOL, VAL_STRING, VAL_VOID } type;
    int i_val = 0;
    double d_val = 0.0;
    bool b_val = false;
    std::string s_val;

    Value() : type(VAL_VOID) {}
    static Value makeInt(int v) { Value val; val.type = VAL_INT; val.i_val = v; val.d_val = v; val.b_val = (v != 0); return val; }
    static Value makeDouble(double v) { Value val; val.type = VAL_DOUBLE; val.d_val = v; val.i_val = (int)v; val.b_val = (v != 0.0); return val; }
    static Value makeBool(bool v) { Value val; val.type = VAL_BOOL; val.b_val = v; val.i_val = v ? 1 : 0; val.d_val = v ? 1.0 : 0.0; return val; }
    static Value makeString(const std::string& v) { Value val; val.type = VAL_STRING; val.s_val = v; return val; }

    double asNumber() const {
        if (type == VAL_DOUBLE) return d_val;
        if (type == VAL_INT) return (double)i_val;
        if (type == VAL_BOOL) return b_val ? 1.0 : 0.0;
        return 0.0;
    }

    bool asBool() const {
        if (type == VAL_BOOL) return b_val;
        if (type == VAL_INT) return i_val != 0;
        if (type == VAL_DOUBLE) return d_val != 0.0;
        return !s_val.empty();
    }

    std::string toString() const {
        std::ostringstream oss;
        switch (type) {
            case VAL_INT: oss << i_val; break;
            case VAL_DOUBLE: oss << d_val; break;
            case VAL_BOOL: oss << (b_val ? "true" : "false"); break;
            case VAL_STRING: oss << s_val; break;
            case VAL_VOID: oss << "void"; break;
        }
        return oss.str();
    }
};

struct ReturnException {
    Value val;
    ReturnException(const Value& v) : val(v) {}
};

class Environment {
public:
    std::vector<std::map<std::string, Value>> scopes;
    Environment() { pushScope(); }
    void pushScope() { scopes.emplace_back(); }
    void popScope() { if (scopes.size() > 1) scopes.pop_back(); }

    void declare(const std::string& name, const Value& val) {
        scopes.back()[name] = val;
    }

    void assign(const std::string& name, const Value& val) {
        for (int i = (int)scopes.size() - 1; i >= 0; --i) {
            auto it = scopes[i].find(name);
            if (it != scopes[i].end()) {
                if (it->second.type == Value::VAL_INT && val.type == Value::VAL_DOUBLE)
                    it->second = Value::makeInt((int)val.d_val);
                else if (it->second.type == Value::VAL_DOUBLE && val.type == Value::VAL_INT)
                    it->second = Value::makeDouble((double)val.i_val);
                else
                    it->second = val;
                return;
            }
        }
        scopes.back()[name] = val;
    }

    Value get(const std::string& name) const {
        for (int i = (int)scopes.size() - 1; i >= 0; --i) {
            auto it = scopes[i].find(name);
            if (it != scopes[i].end()) return it->second;
        }
        throw std::runtime_error("Undefined variable: " + name);
    }
};

struct ASTNode {
    std::string nodeType;
    std::string label;
    std::vector<ASTNode*> children;

    ASTNode(const std::string& type, const std::string& lbl = "")
        : nodeType(type), label(lbl) {}
    virtual ~ASTNode() {
        for (auto* c : children) delete c;
    }

    void addChild(ASTNode* child) {
        if (child) children.push_back(child);
    }

    virtual Value eval(Environment& env) = 0;
    virtual std::string toPython(int indent = 0) const = 0;
    virtual std::string toJSON() const;
};

struct FuncDeclNode;
extern std::map<std::string, FuncDeclNode*> g_functions;

struct ExprNode : public ASTNode {
    ExprNode(const std::string& type, const std::string& lbl = "") : ASTNode(type, lbl) {}
};

struct IntLitNode : public ExprNode {
    int value;
    IntLitNode(int v) : ExprNode("IntLiteral", std::to_string(v)), value(v) {}
    Value eval(Environment&) override { return Value::makeInt(value); }
    std::string toPython(int = 0) const override { return std::to_string(value); }
};

struct FloatLitNode : public ExprNode {
    double value;
    FloatLitNode(double v) : ExprNode("FloatLiteral", std::to_string(v)), value(v) {}
    Value eval(Environment&) override { return Value::makeDouble(value); }
    std::string toPython(int = 0) const override {
        std::ostringstream oss; oss << value; return oss.str();
    }
};

struct BoolLitNode : public ExprNode {
    bool value;
    BoolLitNode(bool v) : ExprNode("BoolLiteral", v ? "true" : "false"), value(v) {}
    Value eval(Environment&) override { return Value::makeBool(value); }
    std::string toPython(int = 0) const override { return value ? "True" : "False"; }
};

struct StringLitNode : public ExprNode {
    std::string value;
    StringLitNode(const std::string& v) : ExprNode("StringLiteral", "\"" + v + "\""), value(v) {}
    Value eval(Environment&) override { return Value::makeString(value); }
    std::string toPython(int = 0) const override { return "\"" + value + "\""; }
};

struct VarNode : public ExprNode {
    std::string name;
    VarNode(const std::string& n) : ExprNode("Identifier", n), name(n) {}
    Value eval(Environment& env) override { return env.get(name); }
    std::string toPython(int = 0) const override { return name; }
};

struct UnaryOpNode : public ExprNode {
    std::string op;
    ExprNode* operand;
    UnaryOpNode(const std::string& o, ExprNode* expr)
        : ExprNode("UnaryOp", o), op(o), operand(expr) {
        addChild(expr);
    }
    Value eval(Environment& env) override;
    std::string toPython(int = 0) const override;
};

struct BinaryOpNode : public ExprNode {
    std::string op;
    ExprNode* left;
    ExprNode* right;
    BinaryOpNode(const std::string& o, ExprNode* l, ExprNode* r)
        : ExprNode("BinaryOp", o), op(o), left(l), right(r) {
        addChild(l);
        addChild(r);
    }
    Value eval(Environment& env) override;
    std::string toPython(int = 0) const override;
};

struct AssignExprNode : public ExprNode {
    std::string name;
    std::string op;
    ExprNode* rhs;
    AssignExprNode(const std::string& n, const std::string& o, ExprNode* r)
        : ExprNode("Assignment", n + " " + o), name(n), op(o), rhs(r) {
        addChild(r);
    }
    Value eval(Environment& env) override;
    std::string toPython(int = 0) const override;
};

struct CallExprNode : public ExprNode {
    std::string funcName;
    std::vector<ExprNode*> args;
    CallExprNode(const std::string& fn, const std::vector<ExprNode*>& a)
        : ExprNode("FunctionCall", fn + "()"), funcName(fn), args(a) {
        for (auto* arg : args) addChild(arg);
    }
    Value eval(Environment& env) override;
    std::string toPython(int = 0) const override;
};

struct StmtNode : public ASTNode {
    StmtNode(const std::string& type, const std::string& lbl = "") : ASTNode(type, lbl) {}
};

struct ExprStmtNode : public StmtNode {
    ExprNode* expr;
    ExprStmtNode(ExprNode* e) : StmtNode("ExprStmt", "expr;"), expr(e) { addChild(e); }
    Value eval(Environment& env) override { return expr ? expr->eval(env) : Value(); }
    std::string toPython(int indent = 0) const override;
};

struct VarDeclNode : public StmtNode {
    std::string varType;
    std::string name;
    ExprNode* init;
    VarDeclNode(const std::string& t, const std::string& n, ExprNode* i = nullptr)
        : StmtNode("VarDecl", t + " " + n), varType(t), name(n), init(i) {
        if (i) addChild(i);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct BlockNode : public StmtNode {
    std::vector<StmtNode*> stmts;
    BlockNode() : StmtNode("Block", "{ ... }") {}
    void addStmt(StmtNode* s) {
        if (s) { stmts.push_back(s); addChild(s); }
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct IfStmtNode : public StmtNode {
    ExprNode* cond;
    StmtNode* thenBranch;
    StmtNode* elseBranch;
    IfStmtNode(ExprNode* c, StmtNode* t, StmtNode* e = nullptr)
        : StmtNode("IfStmt", e ? "if-else" : "if"), cond(c), thenBranch(t), elseBranch(e) {
        addChild(c);
        addChild(t);
        if (e) addChild(e);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct WhileStmtNode : public StmtNode {
    ExprNode* cond;
    StmtNode* body;
    WhileStmtNode(ExprNode* c, StmtNode* b)
        : StmtNode("WhileStmt", "while"), cond(c), body(b) {
        addChild(c);
        addChild(b);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct ForStmtNode : public StmtNode {
    StmtNode* init;
    ExprNode* cond;
    ExprNode* step;
    StmtNode* body;
    ForStmtNode(StmtNode* i, ExprNode* c, ExprNode* s, StmtNode* b)
        : StmtNode("ForStmt", "for"), init(i), cond(c), step(s), body(b) {
        if (i) addChild(i);
        if (c) addChild(c);
        if (s) addChild(s);
        addChild(b);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct PrintStmtNode : public StmtNode {
    std::vector<ExprNode*> args;
    PrintStmtNode(const std::vector<ExprNode*>& a)
        : StmtNode("PrintStmt", "printf"), args(a) {
        for (auto* x : args) addChild(x);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct ReturnStmtNode : public StmtNode {
    ExprNode* expr;
    ReturnStmtNode(ExprNode* e = nullptr) : StmtNode("ReturnStmt", "return"), expr(e) {
        if (e) addChild(e);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct Param {
    std::string type;
    std::string name;
};

struct FuncDeclNode : public ASTNode {
    std::string retType;
    std::string name;
    std::vector<Param> params;
    BlockNode* body;
    FuncDeclNode(const std::string& rt, const std::string& n, const std::vector<Param>& p, BlockNode* b)
        : ASTNode("FuncDecl", rt + " " + n + "()"), retType(rt), name(n), params(p), body(b) {
        addChild(b);
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

struct ProgramNode : public ASTNode {
    std::vector<ASTNode*> decls;
    ProgramNode() : ASTNode("Program", "TranslationUnit") {}
    void addDecl(ASTNode* d) {
        if (d) { decls.push_back(d); addChild(d); }
    }
    Value eval(Environment& env) override;
    std::string toPython(int indent = 0) const override;
};

#endif
