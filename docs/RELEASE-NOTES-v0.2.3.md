# Pocket Scientific Computer v0.2.3 - easier paste on phones

**v0.2.3** fixes pasting on Android Chrome, where the clipboard permission can be blocked and long-pressing the display did not offer Paste.

- **Paste dialog.** A long-press anywhere on the display (the result, the indicator row or the empty space around them) opens a small **PASTE EXPRESSION** dialog. It has a large text box that uses the normal keyboard, so Android's long-press menu and the keyboard's clipboard suggestions offer **Paste**. Tap **OK** to put the text into the expression, then press **=** to evaluate. **CANCEL** closes it.
- **PASTE key.** It still tries the clipboard directly. If access is blocked, denied or unavailable, it opens the same paste dialog instead of only showing a message. After a denial it does not ask for clipboard permission again during that session; it goes straight to the dialog.
- **Display text is not selectable.** Long-pressing the display no longer selects the "=" or the result. Copying still works with the copy buttons.
- **Expression line.** It is at least 44 px tall even when empty, and shows the hint "Type or long-press to paste". Long-pressing the expression line itself still works as before, and Ctrl+V and the paste event are unchanged.

- Website / PWA: https://jalam1001.github.io/pocket-scientific-computer/
- **Android:** download PocketScientificComputer-v0.2.3.apk below. It is signed with the same key as the earlier releases and installs over them.
