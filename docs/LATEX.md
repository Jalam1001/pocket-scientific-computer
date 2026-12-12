# LaTeX input: grammar and limits (v0.4)

    input      := relation ( ("=" | "<" | ">" | "\le" | "\ge" | "\ne") relation )?
    expression := term (("+" | "-" | "\pm") term)*
    term       := unary (("*" | "\cdot" | "\times" | "/" | "\div") unary | implicit unary)*
    unary      := ("-" | "+") unary | power
    power      := postfix ("^" group)?      x^23 = x^2·3, as in TeX
    postfix    := primary ("!" | "'" )*
    primary    := number | letter[_sub] | \greek | \pi | e | i | \infty
                | "(" expression ")" | "[" ... "]" | "{" expression "}" | "|" expression "|"
                | \frac{a}{b} | \dfrac | \tfrac | \frac12 | \sqrt{x} | \sqrt[n]{x}
                | \sin x | \sin^2(x) | \sin^{-1}(x) | \ln x | \log_b x | \exp | \abs-like | \lfloor..\rfloor | \lceil..\rceil
                | \sum_{k=a}^{b} body | \prod ... | \int_a^b body \,dx | \frac{d}{dx} body | \frac{d^2y}{dx^2}
                | \frac{\partial}{\partial x} | \lim_{x\to a} body | \vec{v} | \mathbf{v}
                | \begin{matrix|pmatrix|bmatrix|vmatrix|array|cases|aligned} ... \end{...}

- Ignored: spacing (\, \; \: \! \quad \qquad ~), \left and \right, \displaystyle, \mathrm{...} around names, and trailing punctuation.
- Implicit multiplication binds like *. So 2x, 2\pi r and (a)(b) multiply, and \sin 2x means sin(2x).
- Greek letters (\alpha ... \omega, \theta, \varphi) are variables. \pi is the constant π. e and i are constants.
- f, g, h, F, G, H followed by ( are user function calls (rendered; computed only after a definition, which is a future feature).
- \sec, \csc and \cot become 1/cos, 1/sin and 1/tan.
- Errors give the 0-based character position, for example "\frac{1}{" → position 9. The UI shows a 1-based position with a marker.

## Supported computations in v0.4 (always computed by the C engine)

- Real and complex arithmetic and nested fractions.
- Powers, roots and nth roots.
- Trig, inverse trig and hyperbolic functions, in DEG or RAD.
- ln, log, log_b and exp.
- Absolute value, floor, ceil and factorial.
- Constants.
- Equations y=f(x), r=f(θ) and f(x)=... are plotted with PLOT.

## Recognised and rendered, but not computed (reported as "needs a future capability")

- Integrals, derivatives, sums, products and limits.
- Matrices, vectors and determinants.
- Systems, piecewise definitions and inequalities.
- ±, ∞, user functions, and indexed or vector variables.
- Solving equations.

Example: \int_0^\pi x^2\sin(x)\,dx renders and parses, but shows no number. (Its exact value is π² − 4, which the engine does not yet compute.)
