# Metaresc

C reflection and serialization library. Build, test, debug and git
workflow: the `metaresc-git-debug` skill. Review checklist: the
`metaresc-review` skill.

## Coding rules

- Every type of the library (`src/`), also internal and file-local ones, is
  declared with the Metaresc grammar: `TYPEDEF_STRUCT`, `TYPEDEF_UNION`,
  `TYPEDEF_ENUM`, `TYPEDEF_FUNC`. No plain `typedef struct`, `union` or
  `enum`, and no anonymous `struct { ... }` types.
- The type must be fully serializable:
  - a pointer on an array names its count or size field
    (`{ "count" }, "count_field_name"` or `"size_field_name"`);
  - a field that can not be serialized (an opaque type of another library,
    a handle) is declared with `VOID (type, name)`;
  - a function pointer field has a type declared with `TYPEDEF_FUNC`;
  - a union has a discriminator.
- Give the type and its fields a text comment in the declaration
  (`ATTRIBUTES ( , "comment")`, the fourth element of a field), not a C
  comment next to it.
- A type in a header is declared there with the same grammar; every
  compilation unit gets its own descriptor and the first one is registered.
- A macro made of statements is wrapped in `({ ... })`, not in
  `do { ... } while (0)`.

## Local tests

- Run the local test suite (`make check`) without sanitizers: a separate
  build directory configured with `CC=clang`, `-Werror`,
  `--without-libdwarf --without-perftest --disable-shared`, never the
  source tree.
- Use AddressSanitizer only to confirm or debug a suspected memory bug
  with a single test or repro, or when asked for it.
- Test binaries link the static library and are not relinked when only
  the library changed: delete them before `make check`.

## Documentation

- When a change to `README.md` adds, removes, renames or moves a heading,
  update the table of contents between the `markdown-toc` markers at the
  top in the same change. The TOC lists every heading outside code
  blocks, indented two spaces per level, with GitHub anchors (lower case,
  punctuation other than `-` and `_` removed, spaces replaced by `-`).
  Check that the TOC matches the headings before finishing.
- Examples in `README.md` print with `MR_PRINT`, not `printf`: strings,
  numbers and serialized objects (`(type, pointer)` or
  `(type, pointer, format)`) go as its arguments. Compile and run every
  changed example with gcc and clang, and keep the output shown after it
  equal to what it prints.
