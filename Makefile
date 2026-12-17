# Makefile for C/C++ Lex/YACC (Flex/Bison) Parser & AST Visualizer
# References:
#  - IBM AIX Lex & YACC Program Information (y.tab.h, y.tab.c, lex.yy.c)
#  - GNU Make Manual (variables, pattern rules, automatic variables $@, $<, $^, .PHONY)

CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
LEX      := flex
YACC     := bison
YFLAGS   := -d -v -o y.tab.c

TARGET   := c_parser
SRCS     := y.tab.c lex.yy.c ast.cpp main.cpp
OBJS     := $(SRCS:.cpp=.o)
OBJS     := $(OBJS:.c=.o)

.PHONY: all run check clean

all: $(TARGET)

y.tab.c y.tab.h: parser.y
	$(YACC) $(YFLAGS) $<

lex.yy.c: lexer.l y.tab.h
	$(LEX) -o $@ $<

%.o: %.c
	$(CXX) $(CXXFLAGS) -c $< -o $@

%.o: %.cpp ast.h y.tab.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

check: y.tab.c
	@echo "=== YACC/Bison LALR(1) State & Conflict Report (y.output) ==="
	@head -n 25 y.output || true

run: $(TARGET)
	./$(TARGET) test.c
	python3 output.py

clean:
	rm -f $(TARGET) *.o y.tab.c y.tab.h y.output lex.yy.c ast.json output.py ast_viewer.html
