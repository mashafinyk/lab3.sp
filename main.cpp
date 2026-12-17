#include <cstdio>
#include <fstream>
#include <iostream>
#include "ast.h"

extern FILE* yyin;
extern int yyparse();
extern ProgramNode* root_ast;

static std::string buildHTMLViewer(const std::string& jsonAST, const std::string& srcCode, const std::string& pyCode) {
    std::string html = R"HTML(<!DOCTYPE html>
<html lang="uk">
<head>
<meta charset="UTF-8">
<title>AST Visualizer (D3.js) — C/C++ Parser</title>
<script src="https://d3js.org/d3.v7.min.js"></script>
<style>
  body { margin: 0; font-family: 'Segoe UI', Tahoma, sans-serif; background: #0f172a; color: #f8fafc; display: flex; flex-direction: column; height: 100vh; }
  header { background: #1e293b; padding: 12px 24px; border-bottom: 1px solid #334155; display: flex; justify-content: space-between; align-items: center; }
  header h1 { margin: 0; font-size: 18px; color: #38bdf8; }
  .legend { display: flex; gap: 14px; font-size: 13px; }
  .legend span { display: flex; align-items: center; gap: 6px; }
  .dot { width: 11px; height: 11px; border-radius: 50%; display: inline-block; }
  .main { display: flex; flex: 1; overflow: hidden; }
  #tree-container { flex: 1; position: relative; background: #0f172a; cursor: grab; }
  #tree-container:active { cursor: grabbing; }
  .sidebar { width: 360px; background: #1e293b; border-left: 1px solid #334155; padding: 14px; overflow-y: auto; display: flex; flex-direction: column; gap: 14px; }
  .panel h3 { margin: 0 0 8px 0; font-size: 14px; color: #94a3b8; text-transform: uppercase; letter-spacing: 0.5px; }
  pre { background: #020617; padding: 10px; border-radius: 6px; font-size: 12px; overflow-x: auto; border: 1px solid #334155; margin: 0; color: #e2e8f0; }
  .node circle { stroke-width: 2px; cursor: pointer; }
  .node text { font-size: 12px; fill: #f1f5f9; pointer-events: none; }
  .node .sublabel { font-size: 10px; fill: #94a3b8; }
  .link { fill: none; stroke: #475569; stroke-width: 1.5px; }
  .hint { position: absolute; bottom: 12px; left: 16px; font-size: 12px; color: #64748b; background: rgba(15,23,42,0.8); padding: 4px 10px; border-radius: 4px; }
</style>
</head>
<body>
<header>
  <h1>Abstract Syntax Tree (AST) — D3.js Interactive Viewer</h1>
  <div class="legend">
    <span><i class="dot" style="background:#38bdf8"></i>Program / Func</span>
    <span><i class="dot" style="background:#a855f7"></i>Control Flow</span>
    <span><i class="dot" style="background:#22c55e"></i>Decl / Assign</span>
    <span><i class="dot" style="background:#f59e0b"></i>Operators</span>
    <span><i class="dot" style="background:#ec4899"></i>Literals / IDs</span>
  </div>
</header>
<div class="main">
  <div id="tree-container">
    <div class="hint">Коліщатко миші — масштаб (Zoom) | Перетягування — панорама | Клік по вузлу — згорнути/розгорнути</div>
  </div>
  <div class="sidebar">
    <div class="panel">
      <h3>Вихідний код (C/C++)</h3>
      <pre id="src-code"></pre>
    </div>
    <div class="panel">
      <h3>Згенерований код (Python)</h3>
      <pre id="py-code"></pre>
    </div>
  </div>
</div>
<script>
const astData = )HTML" + jsonAST + R"HTML(;
const sourceCode = )HTML" + srcCode + R"HTML(;
const pythonCode = )HTML" + pyCode + R"HTML(;

document.getElementById("src-code").textContent = sourceCode;
document.getElementById("py-code").textContent = pythonCode;

function nodeColor(type) {
  if (type === "Program" || type === "FuncDecl" || type === "Block") return "#38bdf8";
  if (type.includes("If") || type.includes("While") || type.includes("For") || type.includes("Return")) return "#a855f7";
  if (type.includes("Decl") || type.includes("Assign") || type.includes("Print")) return "#22c55e";
  if (type.includes("Op") || type.includes("Call")) return "#f59e0b";
  return "#ec4899";
}

const container = document.getElementById("tree-container");
const width = container.clientWidth || 1000;
const height = container.clientHeight || 700;

const svg = d3.select("#tree-container").append("svg")
  .attr("width", "100%")
  .attr("height", "100%")
  .call(d3.zoom().scaleExtent([0.2, 3]).on("zoom", (e) => g.attr("transform", e.transform)));

const g = svg.append("g").attr("transform", "translate(80, 50)");

let i = 0;
const root = d3.hierarchy(astData, d => d.children);
root.x0 = height / 2;
root.y0 = 0;

const treeLayout = d3.tree().nodeSize([52, 190]);

function update(source) {
  const treeData = treeLayout(root);
  const nodes = treeData.descendants();
  const links = treeData.links();

  nodes.forEach(d => { d.y = d.depth * 195; });

  const node = g.selectAll("g.node").data(nodes, d => d.id || (d.id = ++i));

  const nodeEnter = node.enter().append("g")
    .attr("class", "node")
    .attr("transform", d => `translate(${source.y0},${source.x0})`)
    .on("click", (event, d) => {
      if (d.children) { d._children = d.children; d.children = null; }
      else { d.children = d._children; d._children = null; }
      update(d);
    });

  nodeEnter.append("circle")
    .attr("r", 9)
    .style("fill", d => d._children ? "#ffffff" : nodeColor(d.data.type))
    .style("stroke", d => nodeColor(d.data.type));

  nodeEnter.append("text")
    .attr("dy", "-0.35em")
    .attr("x", d => d.children || d._children ? -14 : 14)
    .attr("text-anchor", d => d.children || d._children ? "end" : "start")
    .text(d => d.data.type);

  nodeEnter.append("text")
    .attr("class", "sublabel")
    .attr("dy", "1.05em")
    .attr("x", d => d.children || d._children ? -14 : 14)
    .attr("text-anchor", d => d.children || d._children ? "end" : "start")
    .text(d => d.data.label);

  const nodeUpdate = nodeEnter.merge(node);
  nodeUpdate.transition().duration(250)
    .attr("transform", d => `translate(${d.y},${d.x})`);

  nodeUpdate.select("circle")
    .style("fill", d => d._children ? "#ffffff" : nodeColor(d.data.type));

  node.exit().transition().duration(250)
    .attr("transform", d => `translate(${source.y},${source.x})`)
    .remove();

  const link = g.selectAll("path.link").data(links, d => d.target.id);
  const linkEnter = link.enter().insert("path", "g")
    .attr("class", "link")
    .attr("d", d => {
      const o = {x: source.x0, y: source.y0};
      return diagonal(o, o);
    });

  linkEnter.merge(link).transition().duration(250)
    .attr("d", d => diagonal(d.source, d.target));

  link.exit().transition().duration(250)
    .attr("d", d => {
      const o = {x: source.x, y: source.y};
      return diagonal(o, o);
    })
    .remove();

  nodes.forEach(d => { d.x0 = d.x; d.y0 = d.y; });
}

function diagonal(s, d) {
  return `M ${s.y} ${s.x} C ${(s.y + d.y) / 2} ${s.x}, ${(s.y + d.y) / 2} ${d.x}, ${d.y} ${d.x}`;
}

update(root);
</script>
</body>
</html>)HTML";
    return html;
}

static std::string toJSString(const std::string& s) {
    std::ostringstream o;
    o << "\"";
    for (char c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default: o << c; break;
        }
    }
    o << "\"";
    return o.str();
}

int main(int argc, char** argv) {
    const char* inputFile = (argc > 1) ? argv[1] : "test.c";
    FILE* f = fopen(inputFile, "r");
    if (!f) {
        perror("Cannot open input file");
        return 1;
    }

    // Read source code for viewer
    std::ifstream srcStream(inputFile);
    std::string srcCode((std::istreambuf_iterator<char>(srcStream)), std::istreambuf_iterator<char>());

    yyin = f;
    std::cout << "=== 1. Lexical & LALR(1) Syntax Analysis (" << inputFile << ") ===\n";
    if (yyparse() != 0 || !root_ast) {
        std::cerr << "Parsing failed.\n";
        fclose(f);
        return 1;
    }
    fclose(f);
    std::cout << "Parsing succeeded! AST constructed.\n\n";

    // Export AST JSON
    std::string jsonAST = root_ast->toJSON();
    {
        std::ofstream jf("ast.json");
        jf << jsonAST << "\n";
    }
    std::cout << "=== 2. AST Exported to ast.json ===\n\n";

    // Semantic Execution (Interpreter)
    std::cout << "=== 3. Semantic AST Evaluation (Execution) ===\n";
    Environment globalEnv;
    try {
        Value exitVal = root_ast->eval(globalEnv);
        std::cout << "Program finished with return value: " << exitVal.toString() << "\n\n";
    } catch (const std::exception& ex) {
        std::cerr << "Runtime error: " << ex.what() << "\n";
    }

    // Target Code Generation (Transpilation to Python)
    std::string pyCode = root_ast->toPython();
    {
        std::ofstream pf("output.py");
        pf << pyCode;
    }
    std::cout << "=== 4. Target Code Generation (output.py) ===\n";
    std::cout << pyCode << "\n";

    // Interactive D3.js HTML Visualization
    {
        std::ofstream hf("ast_viewer.html");
        hf << buildHTMLViewer(jsonAST, toJSString(srcCode), toJSString(pyCode));
    }
    std::cout << "=== 5. Interactive D3.js AST Viewer saved to ast_viewer.html ===\n";

    delete root_ast;
    return 0;
}
