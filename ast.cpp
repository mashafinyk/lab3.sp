#include "ast.h"

std::map<std::string, FuncDeclNode*> g_functions;

static std::string escapeJSON(const std::string& s) {
    std::ostringstream o;
    for (char c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\b': o << "\\b"; break;
            case '\f': o << "\\f"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default: o << c; break;
        }
    }
    return o.str();
}

static std::string ind(int n) {
    return std::string(n * 4, ' ');
}

std::string ASTNode::toJSON() const {
    std::ostringstream oss;
    oss << "{\"type\":\"" << escapeJSON(nodeType) << "\","
        << "\"label\":\"" << escapeJSON(label) << "\","
        << "\"children\":[";
    for (size_t i = 0; i < children.size(); ++i) {
        if (i > 0) oss << ",";
        oss << children[i]->toJSON();
    }
    oss << "]}";
    return oss.str();
}

Value UnaryOpNode::eval(Environment& env) {
    if (op == "++pre" || op == "--pre") {
        auto* vnode = dynamic_cast<VarNode*>(operand);
        if (!vnode) throw std::runtime_error("Increment requires variable");
        Value cur = env.get(vnode->name);
        double nv = cur.asNumber() + (op == "++pre" ? 1.0 : -1.0);
        Value res = (cur.type == Value::VAL_DOUBLE) ? Value::makeDouble(nv) : Value::makeInt((int)nv);
        env.assign(vnode->name, res);
        return res;
    }
    Value v = operand->eval(env);
    if (op == "-") {
        return (v.type == Value::VAL_DOUBLE) ? Value::makeDouble(-v.d_val) : Value::makeInt(-v.i_val);
    }
    if (op == "!") {
        return Value::makeBool(!v.asBool());
    }
    return v;
}

std::string UnaryOpNode::toPython(int) const {
    if (op == "!") return "(not " + operand->toPython() + ")";
    if (op == "-") return "(-" + operand->toPython() + ")";
    if (op == "++pre") return "(" + operand->toPython() + " + 1)";
    if (op == "--pre") return "(" + operand->toPython() + " - 1)";
    return operand->toPython();
}

Value BinaryOpNode::eval(Environment& env) {
    if (op == "&&") return Value::makeBool(left->eval(env).asBool() && right->eval(env).asBool());
    if (op == "||") return Value::makeBool(left->eval(env).asBool() || right->eval(env).asBool());

    Value l = left->eval(env);
    Value r = right->eval(env);
    bool isFloat = (l.type == Value::VAL_DOUBLE || r.type == Value::VAL_DOUBLE);
    double ld = l.asNumber();
    double rd = r.asNumber();

    if (op == "+") return isFloat ? Value::makeDouble(ld + rd) : Value::makeInt(l.i_val + r.i_val);
    if (op == "-") return isFloat ? Value::makeDouble(ld - rd) : Value::makeInt(l.i_val - r.i_val);
    if (op == "*") return isFloat ? Value::makeDouble(ld * rd) : Value::makeInt(l.i_val * r.i_val);
    if (op == "/") {
        if (rd == 0.0) throw std::runtime_error("Division by zero");
        return isFloat ? Value::makeDouble(ld / rd) : Value::makeInt(l.i_val / r.i_val);
    }
    if (op == "%") {
        if (r.i_val == 0) throw std::runtime_error("Modulo by zero");
        return Value::makeInt(l.i_val % r.i_val);
    }
    if (op == "==") return Value::makeBool(ld == rd);
    if (op == "!=") return Value::makeBool(ld != rd);
    if (op == "<")  return Value::makeBool(ld < rd);
    if (op == ">")  return Value::makeBool(ld > rd);
    if (op == "<=") return Value::makeBool(ld <= rd);
    if (op == ">=") return Value::makeBool(ld >= rd);

    throw std::runtime_error("Unknown binary operator: " + op);
}

std::string BinaryOpNode::toPython(int) const {
    std::string pyOp = op;
    if (op == "&&") pyOp = "and";
    else if (op == "||") pyOp = "or";
    else if (op == "/") pyOp = "//"; // integer-friendly default for C int math
    return "(" + left->toPython() + " " + pyOp + " " + right->toPython() + ")";
}

Value AssignExprNode::eval(Environment& env) {
    Value rval = rhs->eval(env);
    if (op == "=") {
        env.assign(name, rval);
        return env.get(name);
    }
    Value cur = env.get(name);
    bool isFloat = (cur.type == Value::VAL_DOUBLE || rval.type == Value::VAL_DOUBLE);
    double ld = cur.asNumber();
    double rd = rval.asNumber();
    double res = ld;
    if (op == "+=") res = ld + rd;
    else if (op == "-=") res = ld - rd;
    else if (op == "*=") res = ld * rd;
    else if (op == "/=") {
        if (rd == 0.0) throw std::runtime_error("Division by zero");
        res = ld / rd;
    }
    Value out = isFloat ? Value::makeDouble(res) : Value::makeInt((int)res);
    env.assign(name, out);
    return env.get(name);
}

std::string AssignExprNode::toPython(int) const {
    return name + " " + op + " " + rhs->toPython();
}

Value CallExprNode::eval(Environment& env) {
    auto it = g_functions.find(funcName);
    if (it == g_functions.end())
        throw std::runtime_error("Undefined function: " + funcName);
    FuncDeclNode* fn = it->second;
    std::vector<Value> evaluatedArgs;
    for (auto* a : args) evaluatedArgs.push_back(a->eval(env));

    Environment localEnv;
    // Copy global scope variables
    localEnv.scopes[0] = env.scopes[0];
    localEnv.pushScope();
    for (size_t i = 0; i < fn->params.size() && i < evaluatedArgs.size(); ++i) {
        localEnv.declare(fn->params[i].name, evaluatedArgs[i]);
    }
    try {
        fn->body->eval(localEnv);
    } catch (const ReturnException& ret) {
        return ret.val;
    }
    return Value();
}

std::string CallExprNode::toPython(int) const {
    std::ostringstream oss;
    oss << funcName << "(";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << args[i]->toPython();
    }
    oss << ")";
    return oss.str();
}

std::string ExprStmtNode::toPython(int indent) const {
    if (!expr) return "";
    if (auto* u = dynamic_cast<UnaryOpNode*>(expr)) {
        if (u->op == "++pre") return ind(indent) + u->operand->toPython() + " += 1\n";
        if (u->op == "--pre") return ind(indent) + u->operand->toPython() + " -= 1\n";
    }
    return ind(indent) + expr->toPython() + "\n";
}

Value VarDeclNode::eval(Environment& env) {
    Value v;
    if (init) {
        v = init->eval(env);
        if (varType == "int") v = Value::makeInt((int)v.asNumber());
        else if (varType == "float" || varType == "double") v = Value::makeDouble(v.asNumber());
        else if (varType == "bool") v = Value::makeBool(v.asBool());
    } else {
        if (varType == "int") v = Value::makeInt(0);
        else if (varType == "float" || varType == "double") v = Value::makeDouble(0.0);
        else if (varType == "bool") v = Value::makeBool(false);
    }
    env.declare(name, v);
    return v;
}

std::string VarDeclNode::toPython(int indent) const {
    std::string rhs = init ? init->toPython() : (varType == "bool" ? "False" : "0");
    return ind(indent) + name + " = " + rhs + "\n";
}

Value BlockNode::eval(Environment& env) {
    env.pushScope();
    Value last;
    try {
        for (auto* s : stmts) last = s->eval(env);
    } catch (...) {
        env.popScope();
        throw;
    }
    env.popScope();
    return last;
}

std::string BlockNode::toPython(int indent) const {
    if (stmts.empty()) return ind(indent) + "pass\n";
    std::ostringstream oss;
    for (auto* s : stmts) oss << s->toPython(indent);
    return oss.str();
}

Value IfStmtNode::eval(Environment& env) {
    if (cond->eval(env).asBool()) {
        return thenBranch->eval(env);
    } else if (elseBranch) {
        return elseBranch->eval(env);
    }
    return Value();
}

std::string IfStmtNode::toPython(int indent) const {
    std::ostringstream oss;
    oss << ind(indent) << "if " << cond->toPython() << ":\n";
    if (auto* blk = dynamic_cast<BlockNode*>(thenBranch)) oss << blk->toPython(indent + 1);
    else oss << thenBranch->toPython(indent + 1);
    if (elseBranch) {
        oss << ind(indent) << "else:\n";
        if (auto* blk = dynamic_cast<BlockNode*>(elseBranch)) oss << blk->toPython(indent + 1);
        else oss << elseBranch->toPython(indent + 1);
    }
    return oss.str();
}

Value WhileStmtNode::eval(Environment& env) {
    while (cond->eval(env).asBool()) {
        body->eval(env);
    }
    return Value();
}

std::string WhileStmtNode::toPython(int indent) const {
    std::ostringstream oss;
    oss << ind(indent) << "while " << cond->toPython() << ":\n";
    if (auto* blk = dynamic_cast<BlockNode*>(body)) oss << blk->toPython(indent + 1);
    else oss << body->toPython(indent + 1);
    return oss.str();
}

Value ForStmtNode::eval(Environment& env) {
    env.pushScope();
    try {
        if (init) init->eval(env);
        while (!cond || cond->eval(env).asBool()) {
            body->eval(env);
            if (step) step->eval(env);
        }
    } catch (...) {
        env.popScope();
        throw;
    }
    env.popScope();
    return Value();
}

std::string ForStmtNode::toPython(int indent) const {
    std::ostringstream oss;
    if (init) oss << init->toPython(indent);
    std::string c = cond ? cond->toPython() : "True";
    oss << ind(indent) << "while " << c << ":\n";
    if (auto* blk = dynamic_cast<BlockNode*>(body)) oss << blk->toPython(indent + 1);
    else oss << body->toPython(indent + 1);
    if (step) {
        ExprStmtNode tmp(step);
        oss << tmp.toPython(indent + 1);
        tmp.expr = nullptr; // prevent double free
        tmp.children.clear();
    }
    return oss.str();
}

Value PrintStmtNode::eval(Environment& env) {
    std::cout << "[Runtime Output] ";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) std::cout << " ";
        std::cout << args[i]->eval(env).toString();
    }
    std::cout << "\n";
    return Value();
}

std::string PrintStmtNode::toPython(int indent) const {
    std::ostringstream oss;
    oss << ind(indent) << "print(";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << args[i]->toPython();
    }
    oss << ")\n";
    return oss.str();
}

Value ReturnStmtNode::eval(Environment& env) {
    Value v = expr ? expr->eval(env) : Value();
    throw ReturnException(v);
}

std::string ReturnStmtNode::toPython(int indent) const {
    if (expr) return ind(indent) + "return " + expr->toPython() + "\n";
    return ind(indent) + "return\n";
}

Value FuncDeclNode::eval(Environment& env) {
    g_functions[name] = this;
    return Value();
}

std::string FuncDeclNode::toPython(int indent) const {
    std::ostringstream oss;
    oss << ind(indent) << "def " << name << "(";
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << params[i].name;
    }
    oss << "):\n";
    oss << body->toPython(indent + 1);
    return oss.str();
}

Value ProgramNode::eval(Environment& env) {
    for (auto* d : decls) {
        d->eval(env);
    }
    auto it = g_functions.find("main");
    if (it != g_functions.end()) {
        try {
            it->second->body->eval(env);
        } catch (const ReturnException& ret) {
            return ret.val;
        }
    }
    return Value();
}

std::string ProgramNode::toPython(int indent) const {
    std::ostringstream oss;
    oss << "# Auto-generated Python code translated from C/C++ AST\n\n";
    for (auto* d : decls) {
        oss << d->toPython(indent) << "\n";
    }
    if (g_functions.find("main") != g_functions.end()) {
        oss << "if __name__ == \"__main__\":\n";
        oss << "    res = main()\n";
        oss << "    print(\"Exit code:\", res)\n";
    }
    return oss.str();
}
