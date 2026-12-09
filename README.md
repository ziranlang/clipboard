# clipboard

Clipboard bindings for Tao. The native UI platform (X11, Android) owns the
system clipboard; this module exposes plain-text write, read and has-text to
TypeScript applications. Headless native builds leave the platform references
unresolved, and the module then reports empty results instead of failing to
link.

- Sources: `clipboard.c` (C natives), `clipboard.ts` (typed surface).
- Registration: `zx_clipboard_register` binds `clipboard.write`,
  `clipboard.read` and `clipboard.hasText`.
