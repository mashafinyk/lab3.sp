%{
/*
 * LALR(1) Syntax Analyzer (YACC / Bison) for C/C++ subset
 * Reference: IBM Lex & YACC Program Information; Aho & Ullman (Principles of Compiler Design)
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "ast.h"

extern int yylex();
extern int line_num;
void yyerror(const char* s);

ProgramNode* root_ast = nullptr;
%}

%code requires {
    #include <string>
    #include <vector>
    #include "ast.h"
}

%union {
    int ival;
    double fval;
    bool bval;
    char* sval;
    ASTNode* node;
    ExprNode* expr;
    StmtNode* stmt;
    BlockNode* block;
    ProgramNode* prog;
    std::vector<ExprNode*>* expr_list;
    std::vector<Param>* param_list;
}

%token <ival> T_INT_LIT
%token <fval> T_FLOAT_LIT
%token <bval> T_BOOL_LIT
%token <sval> T_STRING_LIT T_ID
%token T_INT T_FLOAT T_DOUBLE T_BOOL T_VOID
%token T_IF T_ELSE T_WHILE T_FOR T_RETURN T_PRINT
%token T_EQ T_NEQ T_LE T_GE T_AND T_OR
%token T_PLUS_ASSIGN T_MINUS_ASSIGN T_MUL_ASSIGN T_DIV_ASSIGN
%token T_INC T_DEC

%type <prog> program translation_unit
%type <node> external_decl function_decl
%type <stmt> stmt var_decl expr_stmt if_stmt while_stmt for_stmt return_stmt print_stmt for_init
%type <block> compound_stmt stmt_list
%type <expr> expr assign_expr logical_or logical_and equality relational additive multiplicative unary primary opt_expr
%type <expr_list> arg_list opt_arg_list
%type <param_list> param_list opt_param_list
%type <sval> type_spec

/* Precedence & Associativity (Aho & Ullman, Shift-Reduce Conflict Resolution) */
%nonassoc LOWER_THAN_ELSE
%nonassoc T_ELSE

%right '=' T_PLUS_ASSIGN T_MINUS_ASSIGN T_MUL_ASSIGN T_DIV_ASSIGN
%left T_OR
%left T_AND
%left T_EQ T_NEQ
%left '<' '>' T_LE T_GE
%left '+' '-'
%left '*' '/' '%'
%right '!' T_INC T_DEC UMINUS

%start program

%%

program
    : translation_unit { root_ast = $1; $$ = $1; }
    ;

translation_unit
    : external_decl {
        $$ = new ProgramNode();
        $$->addDecl($1);
    }
    | translation_unit external_decl {
        $1->addDecl($2);
        $$ = $1;
    }
    ;

external_decl
    : function_decl { $$ = $1; }
    | var_decl      { $$ = $1; }
    ;

type_spec
    : T_INT    { $$ = strdup("int"); }
    | T_FLOAT  { $$ = strdup("float"); }
    | T_DOUBLE { $$ = strdup("double"); }
    | T_BOOL   { $$ = strdup("bool"); }
    | T_VOID   { $$ = strdup("void"); }
    ;

function_decl
    : type_spec T_ID '(' opt_param_list ')' compound_stmt {
        $$ = new FuncDeclNode($1, $2, *$4, $6);
        free($1); free($2); delete $4;
    }
    ;

opt_param_list
    : /* empty */ { $$ = new std::vector<Param>(); }
    | param_list  { $$ = $1; }
    ;

param_list
    : type_spec T_ID {
        $$ = new std::vector<Param>();
        $$->push_back(Param{$1, $2});
        free($1); free($2);
    }
    | param_list ',' type_spec T_ID {
        $1->push_back(Param{$3, $4});
        free($3); free($4);
        $$ = $1;
    }
    ;

compound_stmt
    : '{' stmt_list '}' { $$ = $2; }
    ;

stmt_list
    : /* empty */ { $$ = new BlockNode(); }
    | stmt_list stmt {
        $1->addStmt($2);
        $$ = $1;
    }
    ;

stmt
    : var_decl      { $$ = $1; }
    | expr_stmt     { $$ = $1; }
    | compound_stmt { $$ = $1; }
    | if_stmt       { $$ = $1; }
    | while_stmt    { $$ = $1; }
    | for_stmt      { $$ = $1; }
    | print_stmt    { $$ = $1; }
    | return_stmt   { $$ = $1; }
    ;

var_decl
    : type_spec T_ID ';' {
        $$ = new VarDeclNode($1, $2, nullptr);
        free($1); free($2);
    }
    | type_spec T_ID '=' expr ';' {
        $$ = new VarDeclNode($1, $2, $4);
        free($1); free($2);
    }
    ;

expr_stmt
    : ';'      { $$ = new ExprStmtNode(nullptr); }
    | expr ';' { $$ = new ExprStmtNode($1); }
    ;

/* Dangling-else shift-reduce resolution: prefer shifting T_ELSE */
if_stmt
    : T_IF '(' expr ')' stmt %prec LOWER_THAN_ELSE {
        $$ = new IfStmtNode($3, $5, nullptr);
    }
    | T_IF '(' expr ')' stmt T_ELSE stmt {
        $$ = new IfStmtNode($3, $5, $7);
    }
    ;

while_stmt
    : T_WHILE '(' expr ')' stmt {
        $$ = new WhileStmtNode($3, $5);
    }
    ;

for_init
    : var_decl  { $$ = $1; }
    | expr_stmt { $$ = $1; }
    ;

opt_expr
    : /* empty */ { $$ = nullptr; }
    | expr        { $$ = $1; }
    ;

for_stmt
    : T_FOR '(' for_init opt_expr ';' opt_expr ')' stmt {
        $$ = new ForStmtNode($3, $4, $6, $8);
    }
    ;

print_stmt
    : T_PRINT '(' opt_arg_list ')' ';' {
        $$ = new PrintStmtNode(*$3);
        delete $3;
    }
    ;

return_stmt
    : T_RETURN ';' { $$ = new ReturnStmtNode(nullptr); }
    | T_RETURN expr ';' { $$ = new ReturnStmtNode($2); }
    ;

expr
    : assign_expr { $$ = $1; }
    ;

assign_expr
    : logical_or { $$ = $1; }
    | T_ID '=' assign_expr {
        $$ = new AssignExprNode($1, "=", $3);
        free($1);
    }
    | T_ID T_PLUS_ASSIGN assign_expr {
        $$ = new AssignExprNode($1, "+=", $3);
        free($1);
    }
    | T_ID T_MINUS_ASSIGN assign_expr {
        $$ = new AssignExprNode($1, "-=", $3);
        free($1);
    }
    | T_ID T_MUL_ASSIGN assign_expr {
        $$ = new AssignExprNode($1, "*=", $3);
        free($1);
    }
    | T_ID T_DIV_ASSIGN assign_expr {
        $$ = new AssignExprNode($1, "/=", $3);
        free($1);
    }
    ;

logical_or
    : logical_and { $$ = $1; }
    | logical_or T_OR logical_and { $$ = new BinaryOpNode("||", $1, $3); }
    ;

logical_and
    : equality { $$ = $1; }
    | logical_and T_AND equality { $$ = new BinaryOpNode("&&", $1, $3); }
    ;

equality
    : relational { $$ = $1; }
    | equality T_EQ relational  { $$ = new BinaryOpNode("==", $1, $3); }
    | equality T_NEQ relational { $$ = new BinaryOpNode("!=", $1, $3); }
    ;

relational
    : additive { $$ = $1; }
    | relational '<' additive  { $$ = new BinaryOpNode("<", $1, $3); }
    | relational '>' additive  { $$ = new BinaryOpNode(">", $1, $3); }
    | relational T_LE additive { $$ = new BinaryOpNode("<=", $1, $3); }
    | relational T_GE additive { $$ = new BinaryOpNode(">=", $1, $3); }
    ;

additive
    : multiplicative { $$ = $1; }
    | additive '+' multiplicative { $$ = new BinaryOpNode("+", $1, $3); }
    | additive '-' multiplicative { $$ = new BinaryOpNode("-", $1, $3); }
    ;

multiplicative
    : unary { $$ = $1; }
    | multiplicative '*' unary { $$ = new BinaryOpNode("*", $1, $3); }
    | multiplicative '/' unary { $$ = new BinaryOpNode("/", $1, $3); }
    | multiplicative '%' unary { $$ = new BinaryOpNode("%", $1, $3); }
    ;

unary
    : primary { $$ = $1; }
    | '-' unary %prec UMINUS { $$ = new UnaryOpNode("-", $2); }
    | '!' unary              { $$ = new UnaryOpNode("!", $2); }
    | T_INC T_ID             { $$ = new UnaryOpNode("++pre", new VarNode($2)); free($2); }
    | T_DEC T_ID             { $$ = new UnaryOpNode("--pre", new VarNode($2)); free($2); }
    ;

primary
    : T_INT_LIT    { $$ = new IntLitNode($1); }
    | T_FLOAT_LIT  { $$ = new FloatLitNode($1); }
    | T_BOOL_LIT   { $$ = new BoolLitNode($1); }
    | T_STRING_LIT { $$ = new StringLitNode($1); free($1); }
    | T_ID         { $$ = new VarNode($1); free($1); }
    | T_ID '(' opt_arg_list ')' {
        $$ = new CallExprNode($1, *$3);
        free($1); delete $3;
    }
    | '(' expr ')' { $$ = $2; }
    ;

opt_arg_list
    : /* empty */ { $$ = new std::vector<ExprNode*>(); }
    | arg_list    { $$ = $1; }
    ;

arg_list
    : expr {
        $$ = new std::vector<ExprNode*>();
        $$->push_back($1);
    }
    | arg_list ',' expr {
        $1->push_back($3);
        $$ = $1;
    }
    ;

%%

void yyerror(const char* s) {
    fprintf(stderr, "Syntax error at line %d: %s\n", line_num, s);
}
