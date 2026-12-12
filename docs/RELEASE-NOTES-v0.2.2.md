# Pocket Scientific Computer v0.2.2 - paste an expression

**v0.2.2** lets you paste a math expression copied from a web page, ChatGPT, Excel, Python or a math text, and evaluate it.

## Paste
- The new **PASTE** key in the top row reads the clipboard and puts the text in the expression. On the web it uses `navigator.clipboard.readText`; in the Android app it uses the bundled Capacitor Clipboard plugin.
- Long-press in the expression and choose **Paste**, or press **Ctrl+V**: both work and are handled the same way.
- Pasted text is inserted at the caret and replaces any selected text. If the previous expression has just been evaluated, the paste replaces it.
- Nothing is evaluated until you press **=** or **Enter**. The status line says "Pasted - press = to evaluate".
- If clipboard access is blocked, the app asks you to long-press the expression and choose Paste.

## Accepted formats (handled by the C engine, for pasted and typed input alike)
- Operators: `*`, `/`, `^`, `**` (power), `×`, `·`, `∗`, `⋅`, `÷`, `∕`, the unicode minus `−` and dashes (`–`, `—`, `‐`).
- `sqrt()`, `√`, `∛`, `pi`, `π`, `e`; `ln`, `log`. Radicals may omit parentheses: `√3`, `√ 3`, `sqrt 9`, `∛8`.
- Python / JavaScript prefixes: `math.sin(30)`, `math.sqrt`, `cmath.`, `np.`, `numpy.`, `Math.cos(60)`.
- Implied multiplication: `2pi`, `2π`, `3(4+1)`, `(1+2)(3+4)`, `2sin(30)`, `2√3`.
  **Precedence:** implied multiplication has the same precedence as `*` and `/` and is evaluated left to right, so `1/2pi = (1/2)×π` and `6/2(1+2) = 9`. It binds looser than `^`, so `2π^2 = 2×π²`. A function name followed directly by `(` is a call.
- Whitespace and newlines; a trailing `=` (`2+3=`); full-width characters (`１２＋３×２`).
- Thousands separators such as `1,234.5`, only outside function calls and only when unambiguous (groups of exactly 3 digits). Inside a function call the comma stays an argument separator: `max(1,234)` is 234.
- Text that can't be parsed shows a clear message, for example "Unexpected character '$'", and the status line gives the position.

## Behaviour change
Expressions that v0.1/v0.2 rejected are now valid: `2**3` = 8, `2(3)` = 6, `(1+2)(3)` = 9, `3 4` = 12, `1e` = e.

- Website / PWA: https://jalam1001.github.io/pocket-scientific-computer/
- **Android:** download PocketScientificComputer-v0.2.2.apk below. It is signed with the same key as the earlier releases and installs over them.
