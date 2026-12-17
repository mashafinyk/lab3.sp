%{
/*
 * Lexical Analyzer (Flex / Lex) for C/C++ subset
 * Reference: IBM AIX Lex & YACC Program Information; Aho & Ullman (Principles of Compiler Design)
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "ast.h"
#include "y.tab.h"

int line_num = 1;
%}

%option noyywrap

DIGIT       [0-9]
LETTER      [a-zA-Z_]
ID          {LETTER}({LETTER}|{DIGIT})*

%%

"//".*                  { /* skip C++ single-line comment */ }
"/*"([^*]|\*+[^*/])*\*+"/" {
                            for (int i = 0; yytext[i]; ++i)
                                if (yytext[i] == '\n') line_num++;
                        }

[ \t\r]+                { /* skip whitespace */ }
\n                      { line_num++; }

"int"                   { return T_INT; }
"float"                 { return T_FLOAT; }
"double"                { return T_DOUBLE; }
"bool"                  { return T_BOOL; }
"void"                  { return T_VOID; }
"if"                    { return T_IF; }
"else"                  { return T_ELSE; }
"while"                 { return T_WHILE; }
"for"                   { return T_FOR; }
"return"                { return T_RETURN; }
"print"|"printf"        { return T_PRINT; }
"true"                  { yylval.bval = true; return T_BOOL_LIT; }
"false"                 { yylval.bval = false; return T_BOOL_LIT; }

{DIGIT}+"."{DIGIT}+     { yylval.fval = atof(yytext); return T_FLOAT_LIT; }
{DIGIT}+                { yylval.ival = atoi(yytext); return T_INT_LIT; }
\"([^\\\"]|\\.)*\"      {
                            std::string s(yytext + 1, strlen(yytext) - 2);
                            yylval.sval = strdup(s.c_str());
                            return T_STRING_LIT;
                        }
{ID}                    { yylval.sval = strdup(yytext); return T_ID; }

"=="                    { return T_EQ; }
"!="                    { return T_NEQ; }
"<="                    { return T_LE; }
">="                    { return T_GE; }
"&&"                    { return T_AND; }
"||"                    { return T_OR; }
"+="                    { return T_PLUS_ASSIGN; }
"-="                    { return T_MINUS_ASSIGN; }
"*="                    { return T_MUL_ASSIGN; }
"/="                    { return T_DIV_ASSIGN; }
"++"                    { return T_INC; }
"--"                    { return T_DEC; }

"="                     { return '='; }
"+"                     { return '+'; }
"-"                     { return '-'; }
"*"                     { return '*'; }
"/"                     { return '/'; }
"%"                     { return '%'; }
"<"                     { return '<'; }
">"                     { return '>'; }
"!"                     { return '!'; }
";"                     { return ';'; }
","                     { return ','; }
"("                     { return '('; }
")"                     { return ')'; }
"{"                     { return '{'; }
"}"                     { return '}'; }

.                       { fprintf(stderr, "Lexical error at line %d: unexpected character '%s'\n", line_num, yytext); }

%%
