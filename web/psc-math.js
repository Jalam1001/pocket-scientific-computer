// Pocket Scientific Computer - math representation layer (v0.4).
// LaTeX -> AST parser, conventional syntax -> AST (from the C parser's IR),
// AST -> LaTeX (presentation) and AST -> computational syntax (for the C engine).
// Pure functions: no DOM, no evaluation. Every number is computed by the C/WASM
// engine, and math input is never executed as JavaScript. Schema: psc-ast/1
// (web/psc-ast-1.schema.json, docs/AST.md).

export const AST_VERSION = "psc-ast/5";
export class MathError extends Error {
  constructor(message, pos = 0, kind = "syntax") { super(message); this.pos = pos; this.kind = kind; }
}
const GREEK = new Set(["alpha", "beta", "gamma", "delta", "epsilon", "varepsilon", "zeta", "eta", "theta", "vartheta", "iota", "kappa", "lambda", "mu", "nu", "xi",
  "rho", "varrho", "sigma", "varsigma", "tau", "upsilon", "phi", "varphi", "chi", "psi", "omega", "Gamma", "Delta", "Theta", "Lambda", "Xi", "Pi", "Sigma", "Upsilon", "Phi", "Psi", "Omega"]);
// LaTeX / plain names -> AST function names (AST names follow the C engine)
const FUNCS = { sin: "sin", cos: "cos", tan: "tan", sec: "sec", csc: "csc", cot: "cot", arcsin: "asin", arccos: "acos", arctan: "atan", asin: "asin", acos: "acos", atan: "atan",
  sinh: "sinh", cosh: "cosh", tanh: "tanh", arsinh: "asinh", arcosh: "acosh", artanh: "atanh", asinh: "asinh", acosh: "acosh", atanh: "atanh", ln: "ln", log: "log", lg: "log10",
  exp: "exp", det: "det", max: "max", min: "min", abs: "abs", gcd: "gcd" };
const INV = { sin: "asin", cos: "acos", tan: "atan", sinh: "asinh", cosh: "acosh", tanh: "atanh" };
const PLAIN = ["arcsin", "arccos", "arctan", "sinh", "cosh", "tanh", "asin", "acos", "atan", "sqrt", "sin", "cos", "tan", "sec", "csc", "cot", "exp", "log", "ln", "abs", "pi", "det", "max", "min"];
const SPACE = new Set(["quad", "qquad", "enspace", "thinspace", "medspace", "thickspace", "negthinspace", "displaystyle", "textstyle", "scriptstyle", "limits", "nolimits", "nonumber"]);
const OPCMDS = new Set(["cdot", "times", "div", "pm", "mp", "le", "leq", "ge", "geq", "ne", "neq", "lt", "gt", "to", "rightarrow", "end", "ast"]);
const MATRIX_ENVS = new Set(["matrix", "pmatrix", "bmatrix", "Bmatrix", "vmatrix", "Vmatrix", "smallmatrix"]);
const USER_FN = new Set(["f", "g", "h", "F", "G", "H"]);
const C_FUNCS = new Set(["sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh", "ln", "log", "log10", "log2", "exp", "pow", "sqrt", "cbrt",
  "root", "fact", "nPr", "nCr", "abs", "mod", "recip", "re", "im", "conj", "arg", "polar", "sum", "mean", "median", "var", "varp", "stdev", "stdevp", "min", "max"]);
const GRAPH_NAMES = new Set(["theta", "alpha", "beta", "gamma", "delta", "phi", "omega", "lambda", "tau"]);
const UNI = { "π": ["cmd", "pi"], "θ": ["cmd", "theta"], "α": ["cmd", "alpha"], "β": ["cmd", "beta"], "ω": ["cmd", "omega"], "φ": ["cmd", "phi"], "λ": ["cmd", "lambda"],
  "·": ["sym", "*"], "×": ["sym", "*"], "÷": ["sym", "/"], "−": ["sym", "-"], "–": ["sym", "-"], "√": ["cmd", "sqrt"], "∞": ["cmd", "infty"], "≤": ["cmd", "le"],
  "≥": ["cmd", "ge"], "≠": ["cmd", "ne"], "∑": ["cmd", "sum"], "∏": ["cmd", "prod"], "∫": ["cmd", "int"], "∂": ["cmd", "partial"] };

export const num = (value) => ({ type: "num", value });
const bin = (op, left, right) => ({ type: "bin", op, left, right });
const call = (name, args) => ({ type: "call", name, args });
const doc = (format, text, root) => ({ schema: AST_VERSION, source: { format, text }, root });

// ---------------- LaTeX tokenizer ----------------
function tokenize(src) {
  const toks = [], n = src.length;
  const push = (t, v, pos) => toks.push({ t, v, pos });
  let i = 0;
  while (i < n) {
    const c = src[i];
    if (/\s/.test(c) || c === "$") { i++; continue; }
    if (c === "\\") {
      const m = /^[A-Za-z]+/.exec(src.slice(i + 1));
      if (m) {
        const name = m[0], pos = i; i += 1 + name.length;
        if (name === "left" || name === "right" || /^(big|Big|bigg|Bigg)[lr]?$/.test(name)) {
          while (src[i] === " ") i++;
          if (src[i] === ".") { i++; continue; }
          if (src[i] === "\\" && "{}|".includes(src[i + 1] || "x")) { push("sym", src[i + 1] === "{" ? "(" : src[i + 1] === "}" ? ")" : "|", i); i += 2; }
          continue;
        }
        if (name === "lvert" || name === "rvert" || name === "vert") { push("sym", "|", pos); continue; }
        if (name === "lbrace" || name === "rbrace") { push("sym", name === "lbrace" ? "(" : ")", pos); continue; }
        if (SPACE.has(name)) continue;
        push("cmd", name, pos); continue;
      }
      const d = src[i + 1];
      if (d === undefined) throw new MathError("Lone backslash at the end", i);
      if (d === "\\") { push("sym", "\\\\", i); i += 2; continue; }
      if (",;:! ".includes(d)) { i += 2; continue; }
      if (d === "{" || d === "}") { push("sym", d === "{" ? "(" : ")", i); i += 2; continue; }
      if (d === "|") { push("sym", "|", i); i += 2; continue; }
      throw new MathError("Unknown LaTeX command \\" + d, i);
    }
    if (/[0-9.]/.test(c)) {
      const m = /^(\d+\.?\d*|\.\d+)/.exec(src.slice(i));
      if (!m) throw new MathError("Misplaced '.'", i);
      push("num", m[0], i); i += m[0].length; continue;
    }
    if (/[A-Za-z]/.test(c)) {
      const run = /^[A-Za-z]+/.exec(src.slice(i))[0];
      const name = PLAIN.find((w) => run.startsWith(w));
      if (name) { push("cmd", name, i); i += name.length; continue; }
      push("id", c, i); i++; continue;
    }
    if (UNI[c]) { push(UNI[c][0], UNI[c][1], i); i++; continue; }
    if ("+-*/^_=()[]{}|,!'&<>;".includes(c)) { push("sym", c, i); i++; continue; }
    throw new MathError("Unexpected character '" + c + "'", i);
  }
  push("end", "", n);
  return toks;
}

// ---------------- LaTeX parser ----------------
const PAREN = new WeakSet();
class Parser {
  constructor(src) { this.src = src; this.t = tokenize(src); this.k = 0; this.abs = 0; this.stopD = 0; }
  peek(o = 0) { return this.t[Math.min(this.k + o, this.t.length - 1)]; }
  next() { return this.t[this.k++]; }
  is(t, v, o = 0) { const x = this.peek(o); return x.t === t && (v === undefined || x.v === v); }
  sym(v, o = 0) { return this.is("sym", v, o); }
  cmd(v, o = 0) { return this.is("cmd", v, o); }
  fail(msg, tok = this.peek()) { throw new MathError(msg, tok.pos); }
  expect(v, what) { if (!this.sym(v)) this.fail("Expected " + (what || "'" + v + "'") + (this.peek().t === "end" ? " before the end" : "")); return this.next(); }
  describe(tok) { return tok.t === "end" ? "end of input" : tok.t === "cmd" ? "\\" + tok.v : "'" + tok.v + "'"; }

  top() {
    const items = [this.relation()];
    while (this.sym("\\\\") || this.sym(";")) { this.next(); if (this.peek().t === "end") break; items.push(this.relation()); }
    if (this.peek().t !== "end") this.fail("Unexpected " + this.describe(this.peek()));
    return items.length > 1 ? { type: "system", items } : items[0];
  }
  relop() {
    const x = this.peek();
    if (x.t === "sym" && (x.v === "=" || x.v === "<" || x.v === ">")) return x.v;
    if (x.t === "cmd") return { le: "<=", leq: "<=", ge: ">=", geq: ">=", ne: "!=", neq: "!=", lt: "<", gt: ">" }[x.v] || null;
    return null;
  }
  relation() {
    const left = this.expr();
    const op = this.relop();
    if (!op) return left;
    this.next();
    const right = this.expr();
    if (this.relop()) this.fail("Chained relations are not supported");
    if (op === "=") {
      if (left.type === "call" && USER_FN.has(left.name) && left.args.every((a) => a.type === "var" && !a.index))
        return { type: "def", name: left.name, params: left.args.map((a) => a.name), body: right };
      return { type: "eq", left, right };
    }
    return { type: "rel", op, left, right };
  }
  expr() {
    let a = this.term();
    for (;;) {
      if (this.sym("+")) { this.next(); a = bin("+", a, this.term()); }
      else if (this.sym("-")) { this.next(); a = bin("-", a, this.term()); }
      else if (this.cmd("pm") || this.cmd("mp")) { this.next(); a = bin("pm", a, this.term()); }
      else return a;
    }
  }
  isDiff(o = 0) { // "d x" or "\mathrm{d} x" ends an integral body
    if (this.is("id", "d", o) && (this.is("id", undefined, o + 1) || (this.peek(o + 1).t === "cmd" && GREEK.has(this.peek(o + 1).v)))) return true;
    return this.cmd("mathrm", o) && this.sym("{", o + 1) && this.is("id", "d", o + 2) && this.sym("}", o + 3);
  }
  startsFactor() {
    const x = this.peek();
    if (this.stopD && (this.isDiff() || (this.sym(",") && this.isDiff(1)))) return false;
    if (x.t === "num" || x.t === "id") return true;
    if (x.t === "cmd") return !OPCMDS.has(x.v);
    if (x.t === "sym") return x.v === "(" || x.v === "[" || x.v === "{" || (x.v === "|" && this.abs === 0);
    return false;
  }
  term() {
    let a = this.unary();
    for (;;) {
      if (this.sym("*") || this.cmd("cdot") || this.cmd("times") || this.cmd("ast")) { this.next(); a = bin("*", a, this.unary()); }
      else if (this.sym("/") || this.cmd("div")) { this.next(); a = bin("/", a, this.unary()); }
      else if (this.startsFactor()) a = bin("*", a, this.power());
      else return a;
    }
  }
  unary() {
    if (this.sym("-")) { this.next(); return { type: "neg", arg: this.unary() }; }
    if (this.sym("+")) { this.next(); return this.unary(); }
    return this.power();
  }
  power() {
    let base = this.postfix();
    if (this.sym("^")) {
      this.next();
      base = bin("^", base, this.supArg());
      if (this.sym("^")) this.fail("Double superscript: use braces, e.g. x^{a^{b}}");
      while (this.sym("!")) { this.next(); base = call("fact", [base]); }
    }
    return base;
  }
  postfix() {
    let a = this.primary();
    for (;;) {
      if (this.sym("!")) { this.next(); a = call("fact", [a]); }
      else if (this.sym("'")) { let n = 0; while (this.sym("'")) { this.next(); n++; } a = { type: "deriv", order: n, var: "x", body: a }; }
      else return a;
    }
  }
  // superscript / subscript / \frac argument: {group} or one token (x^23 = x^2*3, \frac12 = 1/2)
  single() {
    const x = this.peek();
    if (x.t === "num" && x.v.length > 1) { this.t.splice(this.k + 1, 0, { t: "num", v: x.v.slice(1), pos: x.pos + 1 }); this.t[this.k] = { t: "num", v: x.v[0], pos: x.pos }; }
    if (this.sym("{")) { this.next(); if (this.sym("}")) this.fail("Empty group {}"); const e = this.relation(); this.expect("}", "'}'"); return e; }
    if (x.t === "num" || x.t === "id" || x.t === "cmd") return this.primary();
    if (this.sym("(")) return this.primary();
    this.fail("Missing argument");
  }
  supArg() {
    if (this.sym("-")) { this.next(); return { type: "neg", arg: this.supArg() }; }
    if (this.sym("+")) { this.next(); return this.supArg(); }
    return this.single();
  }
  group(close) {
    const open = this.next(), items = [this.expr()];
    while (this.sym(",")) { this.next(); items.push(this.expr()); }
    if (!this.sym(close)) this.fail("Missing '" + close + "' for '" + open.v + "' at position " + (open.pos + 1));
    this.next();
    if (items.length > 1) return { type: "vector", items };
    PAREN.add(items[0]);
    return items[0];
  }
  rawName() { // {letters} after \mathrm, \operatorname, \text, \vec ...
    if (!this.sym("{")) { const x = this.next(); if (x.t !== "id" && x.t !== "cmd") this.fail("Expected a name", x); return x.v; }
    this.next(); let s = "";
    while (!this.sym("}")) { const x = this.next(); if (x.t === "end") this.fail("Missing '}'", x); s += x.v; }
    this.next();
    return s;
  }
  primary() {
    const x = this.peek();
    if (x.t === "num") { this.next(); return num(Number(x.v)); }
    if (x.t === "id") {
      this.next();
      if (USER_FN.has(x.v) && this.sym("(")) { const g = this.group(")"); return call(x.v, g.type === "vector" ? g.items : [g]); }
      if (USER_FN.has(x.v) && this.sym("'")) {
        let n = 0; while (this.sym("'")) { this.next(); n++; }
        if (!this.sym("(")) this.fail("Expected '(' after " + x.v + "'");
        const g = this.group(")"), args = g.type === "vector" ? g.items : [g];
        return { type: "deriv", order: n, var: args[0].type === "var" ? args[0].name : "x", body: call(x.v, args) };
      }
      if (x.v === "e" && !this.sym("_")) return { type: "const", name: "e" };
      if (x.v === "i" && !this.sym("_")) return { type: "const", name: "i" };
      return this.indexed({ type: "var", name: x.v });
    }
    if (x.t === "sym") {
      if (x.v === "(") return this.group(")");
      if (x.v === "[") return this.group("]");
      if (x.v === "{") { this.next(); const e = this.expr(); this.expect("}", "'}'"); return e; }
      if (x.v === "|") { this.next(); this.abs++; const e = this.expr(); this.abs--; if (!this.sym("|")) this.fail("Missing closing '|'"); this.next(); return call("abs", [e]); }
      if (x.t === "sym" && (x.v === ")" || x.v === "]" || x.v === "}")) this.fail("Unmatched '" + x.v + "'");
      this.fail(x.v === "\\\\" || x.v === "&" ? "Unexpected " + x.v + " outside a matrix or cases" : "Missing operand before '" + x.v + "'");
    }
    if (x.t === "end") this.fail("Incomplete expression");
    const name = x.v; this.next();
    if (name === "frac" || name === "dfrac" || name === "tfrac" || name === "cfrac") return this.frac(x);
    if (name === "sqrt") {
      let n = null;
      if (this.sym("[")) { this.next(); n = this.expr(); this.expect("]", "']'"); }
      const a = this.single();
      return n ? call("root", [a, n]) : call("sqrt", [a]);
    }
    if (name === "pi") return { type: "const", name: "pi" };
    if (name === "infty") return { type: "const", name: "inf" };
    if (GREEK.has(name)) return this.indexed({ type: "var", name });
    if (FUNCS[name]) return this.fn(FUNCS[name]);
    if (name === "sum" || name === "prod") return this.bigOp(name);
    if (name === "int") return this.integral();
    if (name === "lim") return this.limit();
    if (name === "begin") return this.environment(x);
    if (name === "operatorname") { const nm = this.rawName(); return this.fn(FUNCS[nm] || nm); }
    if (name === "mathrm" || name === "text" || name === "mathit" || name === "textrm") {
      const nm = this.rawName();
      if (nm === "e") return { type: "const", name: "e" };
      if (nm === "i") return { type: "const", name: "i" };
      if (FUNCS[nm]) return this.fn(FUNCS[nm]);
      return this.indexed({ type: "var", name: nm });
    }
    if (name === "vec" || name === "mathbf" || name === "boldsymbol" || name === "overrightarrow") return this.indexed({ type: "var", name: this.rawName(), vec: true });
    if (name === "partial") this.fail("\\partial is only supported inside \\frac{\\partial}{\\partial x}", x);
    if (OPCMDS.has(name)) this.fail("Missing operand before \\" + name, x);
    this.fail("Unsupported LaTeX command \\" + name, x);
  }
  indexed(v) {
    if (this.sym("_")) { this.next(); v.index = this.single(); }
    return v;
  }
  fn(name) {
    let power = null, base = null;
    for (;;) {
      if (this.sym("^")) { this.next(); power = this.supArg(); }
      else if (this.sym("_")) { this.next(); base = this.single(); }
      else break;
    }
    if (power && power.type === "neg" && power.arg.type === "num" && power.arg.value === 1 && INV[name]) { name = INV[name]; power = null; }
    let args;
    if (this.sym("(") || this.sym("[")) { const g = this.group(this.sym("(") ? ")" : "]"); args = g.type === "vector" ? g.items : [g]; }
    else {
      if (!this.startsFactor() && !this.sym("-")) this.fail("Missing argument for \\" + name);
      let a = this.sym("-") ? (this.next(), { type: "neg", arg: this.power() }) : this.power();
      while (this.startsFactor() && !(this.peek().t === "cmd" && (FUNCS[this.peek().v] || ["sum", "prod", "int", "lim"].includes(this.peek().v)))) a = bin("*", a, this.power());
      args = [a];
    }
    if (name === "det" && args[0].type === "call" && args[0].name === "det" && !power) return args[0];
    let node = base ? call("log", [args[0], base]) : call(name, args);
    if (base && name !== "log") this.fail("Only \\log takes a subscript base");
    return power ? bin("^", node, power) : node;
  }
  frac(tok) {
    // derivative forms: \frac{d}{dx} f, \frac{d^2 y}{dx^2}, \frac{\partial f}{\partial x}
    const save = this.k;
    const isD = () => this.is("id", "d") || this.cmd("partial") || (this.cmd("mathrm") && this.sym("{", 1) && this.is("id", "d", 2) && this.sym("}", 3));
    const eatD = () => { if (this.cmd("mathrm")) { this.k += 4; } else this.next(); };
    if (this.sym("{") ) {
      this.next();
      if (isD()) {
        const partial = this.cmd("partial");
        eatD();
        let order = 1;
        if (this.sym("^")) { this.next(); const o = this.single(); if (o.type !== "num") this.fail("Derivative order must be a number"); order = o.value; }
        let body = null;
        if (!this.sym("}")) body = this.expr();
        if (this.sym("}")) {
          this.next();
          if (this.sym("{")) {
            this.next();
            if (isD()) {
              eatD();
              const v = this.next();
              if (v.t !== "id" && !(v.t === "cmd" && GREEK.has(v.v))) this.fail("Expected a variable after d", v);
              if (this.sym("^")) { this.next(); this.single(); }
              this.expect("}", "'}'");
              if (!body) body = this.term();
              return { type: "deriv", order, var: v.v, body, ...(partial ? { partial: true } : {}) };
            }
          }
        }
      }
    }
    this.k = save;
    const a = this.single(), b = this.single();
    return bin("/", a, b);
  }
  bigOp(name) {
    let v = null, from = null, to = null;
    for (let k = 0; k < 2; k++) {
      if (this.sym("_")) { this.next(); const s = this.single(); if (s.type === "eq" && s.left.type === "var") { v = s.left.name; from = s.right; } else from = s; }
      else if (this.sym("^")) { this.next(); to = this.supArg(); }
    }
    const body = this.term();
    return { type: name, var: v, from, to, body };
  }
  integral() {
    let from = null, to = null;
    for (let k = 0; k < 2; k++) {
      if (this.sym("_")) { this.next(); from = this.supArg(); }
      else if (this.sym("^")) { this.next(); to = this.supArg(); }
    }
    let body = num(1);
    this.stopD++;
    if (!this.isDiff()) body = this.expr();
    this.stopD--;
    while (this.sym(",")) this.next();
    if (!this.isDiff()) this.fail("An integral needs a differential such as dx");
    if (this.cmd("mathrm")) this.k += 4; else this.next();
    const v = this.next();
    return { type: "integral", var: v.v, from, to, body };
  }
  limit() {
    if (!this.sym("_")) this.fail("\\lim needs a subscript such as _{x \\to 0}");
    this.next(); this.expect("{", "'{'");
    const v = this.next();
    if (!(this.cmd("to") || this.cmd("rightarrow"))) this.fail("Expected \\to in the limit");
    this.next();
    const to = this.expr(); this.expect("}", "'}'");
    return { type: "limit", var: v.v, to, body: this.term() };
  }
  environment(tok) {
    const env = this.rawName();
    if (env === "array") this.rawName();
    const rows = [[]];
    for (;;) {
      if (this.cmd("end")) { this.next(); const e = this.rawName(); if (e !== env) this.fail("\\begin{" + env + "} ended by \\end{" + e + "}"); break; }
      if (this.peek().t === "end") this.fail("Missing \\end{" + env + "}", tok);
      if (this.sym("&") && rows[rows.length - 1].length === 0 && (env === "aligned" || env === "align")) { this.next(); continue; }
      rows[rows.length - 1].push(this.relation());
      if (this.sym("&")) { this.next(); continue; }
      if (this.sym("\\\\")) { this.next(); if (!this.cmd("end")) rows.push([]); continue; }
      if (!this.cmd("end")) this.fail("Unexpected " + this.describe(this.peek()) + " in " + env);
    }
    if (rows[rows.length - 1].length === 0) rows.pop();
    if (MATRIX_ENVS.has(env) || env === "array") {
      const w = rows[0].length;
      if (rows.some((r) => r.length !== w)) this.fail("Matrix rows have different lengths", tok);
      const mtx = { type: "matrix", rows, delim: env === "array" ? "matrix" : env };
      return env === "vmatrix" ? call("det", [mtx]) : mtx;
    }
    if (env === "cases") {
      if (rows.every((r) => r.length === 2)) return { type: "piecewise", pieces: rows.map((r) => ({ value: r[0], cond: r[1] })) };
      return { type: "system", items: rows.map((r) => r[0]) };
    }
    if (["aligned", "align", "gathered", "gather", "split"].includes(env)) return { type: "system", items: rows.map((r) => r.length === 2 && r[1].type === "eq" ? r[1] : r[0]) };
    this.fail("Unsupported environment " + env, tok);
  }
}
function parseLatex0(text) { return doc("latex", String(text), new Parser(String(text)).top()); }

// ---------------- conventional syntax -> AST (via the C parser's IR) ----------------
function irToAst(code) {
  const st = [], pop = () => st.pop();
  for (const c of code) {
    switch (c.op) {
      case "num":
        if (c.im === 0) st.push(c.re === Math.PI ? { type: "const", name: "pi" } : c.re === Math.E ? { type: "const", name: "e" } : num(c.re));
        else if (c.re === 0 && c.im === 1) st.push({ type: "const", name: "i" });
        else st.push(bin("*", num(c.im), { type: "const", name: "i" }));
        break;
      case "var": st.push({ type: "var", name: c.name }); break;
      case "ans": st.push({ type: "ans" }); break;
      case "neg": st.push({ type: "neg", arg: pop() }); break;
      case "add": case "sub": case "mul": case "div": case "pow": {
        const b = pop(), a = pop();
        st.push(bin({ add: "+", sub: "-", mul: "*", div: "/", pow: "^" }[c.op], a, b)); break;
      }
      case "angle": { const b = pop(), a = pop(); st.push(call("polar", [a, b])); break; }
      case "fact": st.push(call("fact", [pop()])); break;
      case "sq": st.push(bin("^", pop(), num(2))); break;
      case "cube": st.push(bin("^", pop(), num(3))); break;
      case "inv": st.push(bin("/", num(1), pop())); break;
      case "call": st.push(call(c.fn, st.splice(st.length - c.n))); break;
      default: throw new MathError("Unknown IR op " + c.op);
    }
  }
  return st[0];
}
function irParse(engine, s, off) {
  let ir = engine.graph.ir(s, false);
  if (!ir.ok && /^Unknown name/.test(ir.detail)) ir = engine.graph.ir(s, true);
  if (!ir.ok) throw new MathError(ir.detail, (ir.pos || 0) + off);
  return irToAst(ir.code);
}
function parseExpr0(engine, text) {
  const src = String(text);
  const m = /^\s*([A-Za-z]\w*)\s*(\(\s*([A-Za-z]\w*)\s*\))?\s*=(?!=)([\s\S]*)$/.exec(src);
  if (m && m[4].trim()) {
    const off = src.length - m[4].length, body = irParse(engine, m[4], off);
    if (m[2]) return doc("expr", src, { type: "def", name: m[1], params: [m[3]], body });
    return doc("expr", src, { type: "eq", left: { type: "var", name: m[1] }, right: body });
  }
  return doc("expr", src, irParse(engine, src, 0));
}

// ---------------- analysis (structure only, no numbers) ----------------
export function analyzeAst(root) {
  const unsupported = [], free = new Set(), add = (s) => { if (!unsupported.includes(s)) unsupported.push(s); };
  (function walk(n) {
    if (!n || typeof n !== "object") return;
    switch (n.type) {
      case "var": if (n.index) add("indexed variables"); if (n.vec) add("vector variables"); free.add(n.name); return;
      case "const": if (n.name === "inf") add("infinity"); return;
      case "integral": case "limit": case "series": case "sum": case "prod": case "solve": case "deriv": {
        for (const k of ["body", "eq"]) if (n[k]) walk(n[k]);
        const bv = n.var; if (bv) { const had = free.has(bv); for (const k of ["body", "eq"]) if (n[k] && !had) free.delete(bv); }
        for (const k of ["from", "to", "at"]) if (n[k]) { const w = analyzeAst(n[k]); w.unsupported.filter((u) => u !== "infinity").forEach(add); w.freeVars.forEach((v) => free.add(v)); }
        return;
      }
      case "matrix": add("matrices"); break;
      case "vector": add("vectors and tuples"); break;
      case "system": add("systems of equations"); break;
      case "piecewise": add("piecewise functions"); break;
      case "rel": add("inequalities"); break;
      case "bin": if (n.op === "pm") add("\u00b1 (two values)"); break;
      case "call":
        if (n.name === "det") add("determinants");
        else if (!C_FUNCS.has(n.name) && !ADV_FUNCS.has(n.name) && !["sec", "csc", "cot"].includes(n.name)) add("function " + n.name + "(...)");
        break;
    }
    for (const k of ["left", "right", "arg", "body", "from", "to", "index"]) if (n[k]) walk(n[k]);
    for (const k of ["args", "items"]) if (n[k]) n[k].forEach(walk);
    if (n.rows) n.rows.forEach((r) => r.forEach(walk));
    if (n.pieces) n.pieces.forEach((p) => { walk(p.value); walk(p.cond); });
  })(root);
  return { unsupported, freeVars: [...free] };
}

// ---------------- AST -> computational syntax ----------------
const PREC = { "+": 1, "-": 1, pm: 1, "*": 2, "/": 2, "^": 4 };
const isNeg = (n) => n.type === "neg" || (n.type === "num" && n.value < 0);
const precE = (n) => (n.type === "bin" ? PREC[n.op] : isNeg(n) ? 3 : 9);
function fmtNum(v) { if (!Number.isFinite(v)) throw new MathError("Not a finite number", 0, "unsupported"); return String(v); }
function unsup(what) { return new MathError("Not computable yet: " + what, 0, "unsupported"); }
function toExpr0(n) {
  switch (n.type) {
    case "num": return fmtNum(n.value);
    case "const": if (n.name === "inf") throw unsup("infinity"); return n.name;
    case "var": if (n.index || n.vec) throw unsup("indexed or vector variable"); return n.name;
    case "ans": return "Ans";
    case "neg": return "-" + wrapE(n.arg, 4, true);
    case "bin": {
      if (n.op === "pm") throw unsup("\u00b1");
      const p = PREC[n.op];
      return wrapE(n.left, n.op === "^" ? 5 : p, false) + n.op + wrapE(n.right, n.op === "^" ? 4 : p + 1, true);
    }
    case "call": {
      const a = n.args.map(toExpr);
      if (n.name === "sec" || n.name === "csc" || n.name === "cot") return "(1/" + { sec: "cos", csc: "sin", cot: "tan" }[n.name] + "(" + a[0] + "))";
      if (!C_FUNCS.has(n.name)) throw unsup("function " + n.name);
      return n.name + "(" + a.join(",") + ")";
    }
    case "eq": return toExpr(n.left) + "=" + toExpr(n.right);
    case "def": return n.name + "(" + n.params.join(",") + ")=" + toExpr(n.body);
    default: throw unsup(n.type);
  }
}
function wrapE(n, min, right) { const s = toExpr(n); return precE(n) < min || (right && isNeg(n)) ? "(" + s + ")" : s; }

// ---------------- AST -> LaTeX ----------------
const LFN = { sin: "\\sin", cos: "\\cos", tan: "\\tan", sec: "\\sec", csc: "\\csc", cot: "\\cot", asin: "\\arcsin", acos: "\\arccos", atan: "\\arctan", sinh: "\\sinh",
  cosh: "\\cosh", tanh: "\\tanh", ln: "\\ln", log: "\\log", exp: "\\exp", det: "\\det", max: "\\max", min: "\\min" };
const precL = (n) => (n.type === "bin" ? (n.op === "/" ? 8 : PREC[n.op]) : isNeg(n) ? 3 : ["sum", "prod", "integral", "deriv", "limit"].includes(n.type) ? 1.5 : 9);
function varL(name) { return GREEK.has(name) ? "\\" + name : name.length === 1 ? name : "\\mathrm{" + name + "}"; }
function latexNum(v) { const s = fmtNum(v); const m = /^(-?[\d.]+)e([+-]?\d+)$/.exec(s); return m ? m[1] + " \\times 10^{" + Number(m[2]) + "}" : s; }
function wrapL(n, min, right) { const s = toLatex(n); return precL(n) < min || (right && isNeg(n)) ? "\\left(" + s + "\\right)" : s; }
const args = (a) => "\\left(" + a.map(toLatex).join(", ") + "\\right)";
function matrixL(m, env) { return "\\begin{" + env + "} " + m.rows.map((r) => r.map(toLatex).join(" & ")).join(" \\\\ ") + " \\end{" + env + "}"; }
function toLatex0(n) {
  switch (n.type) {
    case "num": return latexNum(n.value);
    case "const": return { pi: "\\pi", e: "e", i: "i", inf: "\\infty" }[n.name];
    case "var": { let s = varL(n.name); if (n.vec) s = "\\vec{" + s + "}"; if (n.index) s += "_{" + toLatex(n.index) + "}"; return s; }
    case "ans": return "\\mathrm{Ans}";
    case "neg": return "-" + wrapL(n.arg, 4, true);
    case "bin": {
      if (n.op === "/") return "\\frac{" + toLatex(n.left) + "}{" + toLatex(n.right) + "}";
      if (n.op === "^") return wrapL(n.left, 9) + "^{" + toLatex(n.right) + "}";
      if (n.op === "*") {
        const l = wrapL(n.left, 2), r = wrapL(n.right, 3, true);
        const dot = /^[\d.-]/.test(r) || n.right.type === "num" || (n.right.type === "bin" && (n.right.op === "/" || (n.right.op === "^" && n.right.left.type === "num"))) || /\\mathrm\{Ans\}$/.test(l);
        return l + (dot ? " \\cdot " : " ") + r;
      }
      return wrapL(n.left, 1) + " " + (n.op === "pm" ? "\\pm" : n.op) + " " + wrapL(n.right, 2, true);
    }
    case "call": {
      const a = n.args;
      switch (n.name) {
        case "sqrt": return "\\sqrt{" + toLatex(a[0]) + "}";
        case "root": return "\\sqrt[" + toLatex(a[1]) + "]{" + toLatex(a[0]) + "}";
        case "cbrt": return "\\sqrt[3]{" + toLatex(a[0]) + "}";
        case "abs": return "\\left|" + toLatex(a[0]) + "\\right|";
        case "fact": return wrapL(a[0], 9) + "!";
        case "log10": return "\\log_{10}" + args(a);
        case "log2": return "\\log_{2}" + args(a);
        case "det": if (a[0] && a[0].type === "matrix") return matrixL(a[0], "vmatrix"); break;
        case "log": if (a.length === 2) return "\\log_{" + toLatex(a[1]) + "}" + args([a[0]]); break;
      }
      if (LFN[n.name]) return LFN[n.name] + args(a);
      if (USER_FN.has(n.name)) return n.name + args(a);
      return "\\operatorname{" + n.name + "}" + args(a);
    }
    case "eq": return toLatex(n.left) + " = " + toLatex(n.right);
    case "def": return n.name + "\\left(" + n.params.map(varL).join(", ") + "\\right) = " + toLatex(n.body);
    case "rel": return toLatex(n.left) + " " + { "<": "<", ">": ">", "<=": "\\le", ">=": "\\ge", "!=": "\\ne" }[n.op] + " " + toLatex(n.right);
    case "system": return "\\begin{cases} " + n.items.map(toLatex).join(" \\\\ ") + " \\end{cases}";
    case "piecewise": return "\\begin{cases} " + n.pieces.map((p) => toLatex(p.value) + " & " + toLatex(p.cond)).join(" \\\\ ") + " \\end{cases}";
    case "vector": return "\\left(" + n.items.map(toLatex).join(", ") + "\\right)";
    case "matrix": return matrixL(n, n.delim || "pmatrix");
    case "sum": case "prod": {
      const sub = n.var ? varL(n.var) + " = " + toLatex(n.from) : n.from ? toLatex(n.from) : null;
      return "\\" + n.type + (sub ? "_{" + sub + "}" : "") + (n.to ? "^{" + toLatex(n.to) + "}" : "") + " " + wrapL(n.body, 2);
    }
    case "integral":
      return "\\int" + (n.from ? "_{" + toLatex(n.from) + "}" : "") + (n.to ? "^{" + toLatex(n.to) + "}" : "") + " " + toLatex(n.body) + " \\, d" + varL(n.var);
    case "deriv": {
      const d = n.partial ? "\\partial" : "d", o = n.order > 1 ? "^{" + n.order + "}" : "";
      return "\\frac{" + d + o + "}{" + d + " " + varL(n.var) + o + "} " + wrapL(n.body, 2);
    }
    case "limit": return "\\lim_{" + varL(n.var) + " \\to " + toLatex(n.to) + "} " + wrapL(n.body, 2);
  }
  throw new MathError("Cannot render node " + n.type);
}

// ---------------- compute (delegates every number to the C engine) ----------------
function rename(n, from, to) { return JSON.parse(JSON.stringify(n), (k, v) => (v && v.type === "var" && v.name === from && !v.index ? { type: "var", name: to } : v)); }
function substitute(n, vars) { return JSON.parse(JSON.stringify(n), (k, v) => (v && v.type === "var" && !v.index && v.name in vars ? num(Number(vars[v.name])) : v)); }
export function graphTarget(root) {
  if (root && root.root) root = root.root;
  let kind = "y", body = root, v = "x", explicit = false;
  if (root.type === "eq" && root.left.type === "var" && !root.left.index) {
    if (root.left.name === "r") { kind = "polar"; v = "theta"; } else if (root.left.name !== "y") return null;
    body = root.right; explicit = true;
  } else if (root.type === "def") {
    if (root.params.length !== 1) return null;
    v = root.params[0]; body = root.body; explicit = true;
    if (v === "theta") kind = "polar"; else if (v !== "x") { body = rename(body, v, "x"); v = "x"; }
  } else if (!["num", "const", "var", "neg", "bin", "call"].includes(root.type)) return null;
  const info = analyzeAst(body);
  if (info.unsupported.length) return null;
  if (!explicit && !info.freeVars.includes(v)) return null;
  if (info.freeVars.some((n) => n.length > 1 && !GRAPH_NAMES.has(n))) return null;
  try { return { kind, var: v, expr: toExpr(body), params: info.freeVars.filter((n) => n !== v) }; } catch { return null; }
}
export function resultLatex(text) {
  return String(text).replace(/(-?[\d.]+)E([+-]?\d+)/g, (m, a, e) => a + " \\times 10^{" + Number(e) + "}").replace(/∠/g, "\\angle ").replace(/°/g, "^{\\circ}").replace(/−/g, "-");
}
function computeAst0(engine, root, opts = {}) {
  if (root && root.root) root = root.root;
  const info = analyzeAst(root), g = graphTarget(root);
  if (root.type === "eq" || root.type === "def") {
    if (g) return { ok: false, status: "graph", graph: g, detail: "This is a function of " + g.var + ": use PLOT to graph it." };
    return { ok: false, status: "unsupported", unsupported: ["equation solving", ...info.unsupported.filter((u) => u !== "equation solving")],
      detail: "Recognised as an equation. Solving equations is a future capability; no value is shown." };
  }
  if (info.unsupported.length)
    return { ok: false, status: "unsupported", unsupported: info.unsupported, detail: "Recognised and rendered, but computing " + info.unsupported.join(", ") + " is a future capability. No value is shown." };
  const vars = opts.vars || {}, free = info.freeVars.filter((v) => !(v in vars));
  if (free.length) return { ok: false, status: "variables", variables: free, graph: g, detail: "Contains " + (free.length > 1 ? "variables " : "the variable ") + free.join(", ") + (g ? ": use PLOT to graph it, or give values." : ": give values to compute.") };
  const expr = toExpr(Object.keys(vars).length ? substitute(root, vars) : root);
  const old = engine.getAngle();
  if (opts.angle) engine.setAngle(opts.angle === "rad" ? 1 : 0);
  let r;
  try { r = engine.evaluate(expr); } finally { if (opts.angle) engine.setAngle(old); }
  if (!r.ok) return { ok: false, status: "error", error: r.err, detail: r.detail || r.text, expr };
  return { ok: true, status: "ok", text: r.text, re: r.re, im: r.im, latex: resultLatex(r.text), expr };
}
export function stripAst(n) { return JSON.parse(JSON.stringify(n)); }


// ---------------- v0.6: advanced algebra / special functions / discrete maths (computed in C/WASM) ----------------
export const ADV_FUNCS = new Set(["gamma", "beta", "erf", "erfc", "zeta", "besselj", "bessely", "besseli", "besselk", "ellipk", "ellipe", "ellipf", "hyp2f1", "hyp1f1",
  "legendre", "hermite", "laguerre", "chebyshevt", "chebyshevu", "grad", "div", "curl", "laplacian", "jacobian", "hessian", "factor", "apart", "simplify", "together", "cancel",
  "subs", "idiff", "nderiv", "isprime", "nextprime", "prime", "factorint", "gcd", "lcm", "powmod", "invmod", "binomial", "factorial", "fib", "fibonacci", "lucas", "catalan",
  "seq", "truthtable", "and", "or", "not", "xor", "implies", "expand",
  // v0.6.1 linear algebra, differential equations, transforms, signals
  "det", "inv", "rank", "trace", "transpose", "ctranspose", "eig", "eigvals", "lu", "qr", "chol", "svd", "expm", "pinv", "cond", "norm", "mmul", "madd", "msub", "mpow", "linsolve", "lstsq", "dot", "cross", "eye",
  "odesolve", "dsolve", "bvp", "heat", "wave", "laplace2d", "laplace", "invlaplace", "fourier", "ifourier", "fourierseries",
  "fft", "ifft", "dft", "spectrum", "convolve", "xcorr", "filter", "fir", "butter2", "freqz",
  // v0.6.2 numerical methods, optimization, statistics, visualization grids
  "fzero", "proots", "nsolve", "quadn", "interp", "spline", "fminbnd", "minimize", "cminimize", "linprog", "nlfit", "regress", "describe", "corr", "pdf", "cdf", "icdf", "ci",
  "ztest", "ttest", "ttest2", "pairedt", "chi2gof", "chi2ind", "ftest", "rng", "mcpi", "mcint", "surface", "contour", "vfield"]);
const ADV_RE = new RegExp("(^|[^A-Za-z_\\d.])(" + [...ADV_FUNCS].join("|") + ")\\s*\\(");
const texEsc = (s) => s.replace(/[\\{}_^#&%$~]/g, (c) => ({ "\\": "\\backslash ", "{": "\\{", "}": "\\}", "_": "\\_", "^": "\\hat{}", "#": "\\#", "&": "\\&", "%": "\\%", "$": "\\$", "~": "\\sim " })[c]);
function advText(src) { return ADV_RE.test(src) || /\[/.test(src); }

// ---------------- v0.5: computer algebra commands (parsed here, computed in C/WASM) ----------------
export const AST_COMPAT = ["psc-ast/1", "psc-ast/2", "psc-ast/3", "psc-ast/4", "psc-ast/5"];
const CAS_CMDS = new Set(["diff", "integrate", "int", "nintegrate", "limit", "lim", "taylor", "series", "solve", "sum", "prod"]);
const CAS_TYPES = new Set(["deriv", "integral", "limit", "series", "solve", "sum", "prod"]);
function splitTop(s, sep) {
  const out = []; let depth = 0, cur = "";
  for (let k = 0; k < s.length; k++) {
    const ch = s[k];
    if ("([{".includes(ch)) depth++;
    else if (")]}".includes(ch)) depth--;
    if (depth === 0 && ch === sep && !(sep === "=" && (s[k + 1] === "=" || s[k - 1] === "<" || s[k - 1] === ">" || s[k - 1] === "!"))) { out.push(cur); cur = ""; continue; }
    cur += ch;
  }
  out.push(cur);
  return out;
}
function wholeCall(src, open) { // index of the ')' matching src[open] must be the last char
  let depth = 0;
  for (let k = open; k < src.length; k++) { if (src[k] === "(") depth++; else if (src[k] === ")") { depth--; if (depth === 0) return src.slice(k + 1).trim() === "" || /^\\right\s*$/.test(src.slice(k + 1)) ? k : -1; } }
  return -1;
}
const isIdent = (s) => /^\s*\\?[A-Za-z]\w*\s*$/.test(s);
function boundNode(t, parseOne) {
  const s = t.trim();
  if (/^\+?(inf|oo|infinity|\\infty)$/.test(s)) return { type: "const", name: "inf" };
  if (/^-(inf|oo|infinity|\\infty)$/.test(s)) return { type: "neg", arg: { type: "const", name: "inf" } };
  return parseOne(s);
}
function casNode(cmd, args, parseOne) {
  const V = (t) => t.trim().replace(/^\\/, "");
  const freeOf = (n) => analyzeAst(n).freeVars;
  if (cmd === "solve") {
    if (args.length < 1 || args.length > 2) throw new MathError("Use solve(equation, x)");
    const sides = splitTop(args[0], "=");
    const left = parseOne(sides[0]), right = sides.length > 1 ? parseOne(sides.slice(1).join("=")) : num(0);
    const eq = { type: "eq", left, right };
    let v = args[1] ? V(args[1]) : null;
    if (!v) { const f = [...new Set([...freeOf(left), ...freeOf(right)])]; if (f.length !== 1) throw new MathError("Say which variable to solve for: solve(equation, x)"); v = f[0]; }
    return { type: "solve", var: v, eq };
  }
  if (args.length < 2 || !isIdent(args[1])) return null;
  const body = parseOne(args[0]), v = V(args[1]);
  switch (cmd) {
    case "diff": {
      let node = body, k = 1;
      const order = args[2] && /^\s*\d+\s*$/.test(args[2]) ? Number(args[2]) : 1;
      node = { type: "deriv", order, var: v, body };
      for (k = order > 1 || (args[2] && /^\s*\d+\s*$/.test(args[2])) ? 3 : 2; k < args.length; k++) node = { type: "deriv", order: 1, var: V(args[k]), body: node, partial: true };
      if (freeOf(body).length > 1) node.partial = true;
      return node;
    }
    case "integrate": case "int": case "nintegrate": {
      if (args.length !== 2 && args.length !== 4) throw new MathError("Use integrate(f, x) or integrate(f, x, a, b)");
      const n = { type: "integral", var: v, body };
      if (args.length === 4) { n.from = boundNode(args[2], parseOne); n.to = boundNode(args[3], parseOne); }
      if (cmd === "nintegrate") n.numeric = true;
      return n;
    }
    case "limit": case "lim":
      if (args.length !== 3) throw new MathError("Use limit(f, x, a)");
      return { type: "limit", var: v, to: boundNode(args[2], parseOne), body };
    case "taylor": case "series":
      return { type: "series", var: v, at: args[2] ? parseOne(args[2]) : num(0), order: args[3] ? Number(args[3]) : 5, body };
    case "sum": case "prod":
      if (args.length !== 4) return null;
      return { type: cmd, var: v, from: boundNode(args[2], parseOne), to: boundNode(args[3], parseOne), body };
  }
  return null;
}
function tryCasExpr(engine, src) {
  const m = /^\s*([A-Za-z]\w*)\s*\(/.exec(src);
  if (!m || !CAS_CMDS.has(m[1])) return null;
  const open = m[0].length - 1, close = wholeCall(src, open);
  if (close < 0) return null;
  const node = casNode(m[1], splitTop(src.slice(open + 1, close), ","), (t) => irParse(engine, t, 0));
  return node ? doc("expr", src, node) : null;
}
function tryCasLatex(src) {
  const m = /^\s*\\(?:operatorname|mathrm|text)\s*\{\s*([A-Za-z]+)\s*\}\s*(?:\\left)?\s*\(/.exec(src);
  if (!m || !CAS_CMDS.has(m[1])) return null;
  const open = m[0].length - 1, close = wholeCall(src, open);
  if (close < 0) return null;
  let inner = src.slice(open + 1, close).replace(/\\right\s*$/, "");
  const node = casNode(m[1], splitTop(inner, ","), (t) => parseLatex0(t).root);
  return node ? doc("latex", src, node) : null;
}
export function parseLatex(text) {
  let src = String(text).replace(/\\mathcal\{L\}\^\{-1\}\s*\\left\\\{([\s\S]*?)\\right\\\}/g, "\\operatorname{invlaplace}\\left($1, s, t\\right)").replace(/\\mathcal\{L\}\s*\\left\\\{([\s\S]*?)\\right\\\}/g, "\\operatorname{laplace}\\left($1, t, s\\right)").replace(/\\Gamma\s*(?=\(|\\left)/g, "\\operatorname{gamma}").replace(/\\zeta\s*(?=\(|\\left)/g, "\\operatorname{zeta}");
  let dir = 0;
  const m = /\\lim_\{\s*([A-Za-z]\w*|\\[A-Za-z]+)\s*\\to\s*([^{}]*?)\s*\^\s*\{?\s*([+-])\s*\}?\s*\}/.exec(src);
  if (m) { dir = m[3] === "+" ? 1 : -1; src = src.slice(0, m.index) + "\\lim_{" + m[1] + "\\to " + m[2] + "}" + src.slice(m.index + m[0].length); }
  const d = tryCasLatex(src) || parseLatex0(src);
  if (dir && d.root.type === "limit") d.root.dir = dir;
  d.source.text = String(text);
  return d;
}
export function parseExpr(engine, text) {
  const src = String(text);
  if (advText(src) || /^\s*(sum|prod|product)\s*\(/.test(src)) { const hd = /^\s*([A-Za-z]\w*)\s*\(/.exec(src); return doc("expr", src, { type: "cas", text: src.trim(), ...(hd && ADV_FUNCS.has(hd[1]) ? { fn: hd[1] } : {}) }); }
  let cas;
  try { cas = tryCasExpr(engine, src); } catch (e) { if (/^\s*(limit|sum|prod|product|integrate|diff|taylor|series|solve|nintegrate)\s*\(/.test(src)) return doc("expr", src, { type: "cas", text: src.trim() }); throw e; }
  if (cas) return cas;
  const sides = splitTop(src, "=");
  if (sides.length === 2 && sides[1].trim() && !/^\s*[A-Za-z]\w*\s*(\(\s*[A-Za-z]\w*\s*\))?\s*$/.test(sides[0]))
    return doc("expr", src, { type: "eq", left: irParse(engine, sides[0], 0), right: irParse(engine, sides[1], sides[0].length + 1) });
  return parseExpr0(engine, text);
}
export function isCas(root) {
  let found = false;
  (function walk(n) { if (!n || typeof n !== "object" || found) return; if (n.type === "cas" || (n.type === "call" && ADV_FUNCS.has(n.name))) { found = true; return; } if (CAS_TYPES.has(n.type) && !(n.type === "deriv" && n.body && n.body.type === "call" && USER_FN.has(n.body.name))) { found = true; return; } for (const k of Object.keys(n)) { const v = n[k]; if (Array.isArray(v)) v.forEach(walk); else if (v && typeof v === "object") walk(v); } })(root);
  return found;
}
export function toExpr(n) {
  switch (n.type) {
    case "const": if (n.name === "inf") return "inf"; break;
    case "cas": return n.text;
    case "call": if (ADV_FUNCS.has(n.name)) return n.name + "(" + n.args.map(toExpr).join(",") + ")"; break;
    case "vector": return "[" + n.items.map(toExpr).join(",") + "]";
    case "matrix": return "[" + n.rows.map((r) => "[" + r.map(toExpr).join(",") + "]").join(",") + "]";
    case "neg": if (n.arg.type === "const" && n.arg.name === "inf") return "-inf"; break;
    case "deriv": if (n.body.type === "call" && USER_FN.has(n.body.name)) break; return "diff(" + toExpr(n.body) + "," + n.var + (n.order > 1 ? "," + n.order : "") + ")";
    case "integral": return (n.numeric ? "nintegrate(" : "integrate(") + toExpr(n.body) + "," + n.var + (n.from || n.to ? "," + (n.from ? toExpr(n.from) : "-inf") + "," + (n.to ? toExpr(n.to) : "inf") : "") + ")";
    case "limit": return "limit(" + toExpr(n.body) + "," + n.var + "," + toExpr(n.to) + (n.dir ? "," + n.dir : "") + ")";
    case "series": return "taylor(" + toExpr(n.body) + "," + n.var + "," + toExpr(n.at) + "," + n.order + ")";
    case "solve": return "solve(" + toExpr(n.eq.left) + "=" + toExpr(n.eq.right) + "," + n.var + ")";
    case "sum": case "prod": if (n.var && n.from && n.to) return n.type + "(" + toExpr(n.body) + "," + n.var + "," + toExpr(n.from) + "," + toExpr(n.to) + ")"; break;
  }
  return toExpr0(n);
}
export function toLatex(n) {
  switch (n.type) {
    case "cas": return "\\texttt{" + texEsc(n.text) + "}";
    case "limit": if (n.dir) return "\\lim_{" + varL(n.var) + " \\to " + toLatex(n.to) + "^{" + (n.dir > 0 ? "+" : "-") + "}} " + toLatex(n.body); break;
    case "call": if (ADV_FUNCS.has(n.name)) return (n.name === "gamma" ? "\\Gamma" : n.name === "zeta" ? "\\zeta" : "\\operatorname{" + n.name + "}") + "\\left(" + n.args.map(toLatex).join(", ") + "\\right)"; break;
    case "series": return "\\operatorname{taylor}\\left(" + toLatex(n.body) + ", " + varL(n.var) + ", " + toLatex(n.at) + ", " + n.order + "\\right)";
    case "solve": return "\\operatorname{solve}\\left(" + toLatex(n.eq) + ", " + varL(n.var) + "\\right)";
  }
  return toLatex0(n);
}
function casCompute(engine, root, opts) {
  const vars = opts.vars || {};
  let expr;
  try { expr = toExpr(Object.keys(vars).length ? substitute(root, vars) : root); } catch (e) { return { ok: false, status: "unsupported", unsupported: [e.message], detail: e.message }; }
  const r = engine.cas(expr);
  if (!r.ok) return { ok: false, status: r.status, ...(r.status === "unsupported" ? { unsupported: [r.detail] } : {}), detail: r.detail, expr, cas: true };
  const approx = Array.isArray(r.approx) ? r.approx : r.approx;
  return { ok: true, status: "ok", cas: true, op: r.op, text: r.exact, latex: r.latex, approx, numeric: r.numeric, method: r.method, errorEstimate: r.errorEstimate, note: r.note, roots: r.roots, rootsLatex: r.rootsLatex, expr, ...(r.data ? { data: r.data } : {}) };
}
export function solveTarget(root) { // equation in exactly one unknown that is not a graph form
  if (!root || root.type !== "eq" || graphTarget(root)) return null;
  const f = analyzeAst(root).freeVars;
  return f.length === 1 ? { type: "solve", var: f[0], eq: root } : null;
}
export function computeAst(engine, root, opts = {}) {
  if (root && root.root) root = root.root;
  if (isCas(root)) return casCompute(engine, root, opts);
  const s = solveTarget(root);
  if (s) return casCompute(engine, s, opts);
  return computeAst0(engine, root, opts);
}
