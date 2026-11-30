---
name: metaresc-git-debug
description: Git workflow and build/debug recipes for the Metaresc C library. Covers building and testing in a podman Ubuntu container, running tests under AddressSanitizer and valgrind, writing regression tests (including hostile-input tests for the loaders), and committing, exporting patches, pushing and opening PRs when `gh` is not installed. Use when building, testing, debugging, reviewing or committing changes in this repository.
---

# Metaresc: git and debugging

Metaresc is a C reflection and serialization library built with autotools
(`autogen.sh`, `configure`, `make check`). The reference CI is
`.github/workflows/test.yml` (Ubuntu with gcc and clang, ASan job, valgrind job,
macOS, FreeBSD, Windows). Docker is not used; podman is.

## Build and test in a container

Never build in the working tree. Build in a throwaway copy inside the container.
Image recipe (Ubuntu 24.04 with `autoconf automake libtool pkg-config flex bison
libxml2-dev libyaml-dev libtirpc-dev check valgrind python3 gcc clang make git`):

```bash
podman build -t metaresc-build -f Containerfile .
```

To test exactly what is committed, export the branch first and mount that:

```bash
T=$(mktemp -d) && git archive HEAD | tar -x -C "$T"
podman run --rm -v "$T:/ro:ro" metaresc-build bash -c '
  cp -a /ro /build && cd /build && ./autogen.sh >/dev/null 2>&1 &&
  ./configure CFLAGS="-I/usr/include/tirpc -Werror" LIBS=-ltirpc CC=gcc --without-libdwarf &&
  make -j2 && make check -j1'
```

Things that bit us:

- **Do not use more than `-j2` for `make check`.** The tests are huge
  preprocessor-generated translation units (`MR_PP_DEPTH` 256) and `cc1` gets
  OOM-killed on the default 8 GiB podman machine (`Killed signal terminated
  program cc1`). `-j1` is safe.
- `-I/usr/include/tirpc` and `-ltirpc` are required on Ubuntu for XDR
  (`rpc/types.h`). `-ltirpc` must come after `libmetaresc.a` on a link line.
- `--without-libdwarf` skips the libdwarf submodule build. Use it for sanitizer
  and quick runs. (With clang ASan flags, libdwarf's `dwarfdump` failed to link
  because the ASan runtime is missing; see below.)
- `MR_ADD_TYPES` only exists when configure detects `__builtin_dump_struct`
  with extra arguments (clang 15+). Configure with `CC=clang` to test it. A
  library configured with gcc compiles it out.
- The container is aarch64 on Apple silicon. Do not assume x86 behavior.

## Sanitizers and valgrind

Run the local suite without sanitizers (see `CLAUDE.md`, "Local tests").
Sanitizers are for confirming a suspected memory bug, or when asked.

- **ASan/UBSan: use gcc.** The clang package in the image has no ASan runtime
  (`libclang_rt.asan-aarch64.a` missing). Configure with the sanitizer flags
  and `--without-libdwarf`:

  ```bash
  A="-I/usr/include/tirpc -Werror -fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer"
  ./configure CFLAGS="$A" LIBS=-ltirpc CC=gcc --without-libdwarf
  make -C src -j2 && make -C tests <test> -j2 && (cd tests && ./<test>)
  ```

  Rebuilding only part of the tree with different flags gives "ASan runtime does
  not come first in initial library list". Reconfigure and rebuild everything.
  Keep leak detection on when checking a fix; set `ASAN_OPTIONS=detect_leaks=0`
  only when you just want the overflow report.
- **valgrind:** run `make valgrind` in `tests/`. It runs the suite with
  `--leak-check=full --error-exitcode=1`. For a faster run configure with
  `--without-libdwarf --without-perftest` (skips the perf and libdwarf tests;
  this gave 56 of the 61 tests) and set `CK_TIMEOUT_MULTIPLIER=6`. CI runs the
  full set with `CK_TIMEOUT_MULTIPLIER=3`; the skipped tests were not timed.

## Debugging a suspected bug

1. Read the code path first. Loaders funnel through a few choke points:
   `mr_load` and `mr_set_crossrefs` in `src/mr_load.c`, and `src/xdr.c` for the
   binary format. In a review of the text loaders (JSON, XML, YAML) the buffers
   were sized from the input and cross references went through the
   bounds-checked `mr_set_crossrefs`, while the XDR loader read lengths straight
   from the stream, so look at the XDR loader first for untrusted-input bugs.
2. Reproduce with a regression test, not a one-off program (see below).
3. **Prove the test catches the bug.** Build it against the source from before
   the fix and confirm it fails (under ASan for memory bugs), then against the fix
   and confirm it passes. Use the commit before the fix by SHA
   (`git show <fix-sha>^:src/xdr.c > src/xdr.c`). Counting `HEAD~N` is error
   prone once more commits are added on top, and a wrong N silently tests the
   fixed code.
4. Check the fix on both gcc and clang, then ASan and valgrind.

## Writing tests

- Tests live in `tests/*.c`, use `tests/regression.h` (`START_TEST`,
  `MAIN_TEST_SUITE`, `ASSERT_SAVE_LOAD`) and are listed in `check_PROGRAMS` in
  `tests/Makefile.am`. XDR tests belong inside `if HAVE_XDR`.
- Round-trip tests only load what the library saved. To test a loader against
  hostile input, build the stream with the library's own encoder:
  `mr_xdrra_create (&xdrs, &ra, XDR_ENCODE)` then `xdr_uint32_t` for the header
  (the protocol is `uint32_t`, not `u_int`) and `xdr_opaque` for the payload. See
  `tests/xdr_hostile.c`. Keep a valid round-trip beside each hostile case as a
  positive control.
- A field is `MR_TYPE_CHAR_ARRAY` (decoded by `xdr_char_array_`) when declared
  through a `typedef char name[N]`. A plain `(char, x, [N])` field is a generic
  array handled by `xdr_load_array`. Pick the type that reaches the code under
  test; check the sanitizer backtrace to confirm which function was hit.
- `mr_free` is plain `free`, so `MR_FREE (NULL)` is fine.
- Fill "orig" objects with `memset (&x, 0x55, sizeof (x))` so uninitialized reads
  show up.

## Behavior worth knowing (documented in README.md)

- `MR_PRINT` of a bare struct (no type) serializes it by address and prints an
  extra pair of braces. Use `(type, &obj)` for the plain output.
- JSON output is `"key": value`. The 2-argument `MR_LOAD_*` form returns the
  struct by value, so self references to the root depend on the compiler.
- When changing README examples, compile and run them (gcc and clang) and diff the
  output with the documented block. Several were stale before.

## Git workflow

- Commit subjects are short and prefixed with the area: `xdr: ...`, `tests: ...`,
  `docs: ...`, `CI: ...`. Explain the why in the body.
- Add the attribution trailer the session instructs for commits and PR bodies.
- Work on a branch (`fix/...`, `tests/...`, `docs/...`), never directly on
  `master`. One logical change per commit. Do not amend, rebase or force-push
  commits that were pushed or shared without asking.
- Export patches with `git format-patch origin/master..<branch> -o <dir>` and
  apply with `git am`. `git am` keeps author, message and trailers. Check with
  `git apply --check` first when the base may have moved.
- Use `git archive HEAD` to test committed content; the working tree may contain
  untracked scratch files.
- **No `gh` CLI here, and HTTPS has no stored credentials.** SSH works. Push
  without touching the `origin` config:

  ```bash
  git push -u git@github.com:alexanderchuranov/Metaresc.git <branch>
  ```

  (This sets the upstream to the raw URL; `git branch --unset-upstream` tidies it.)
- **Open the PR in the browser** (Claude in Chrome if connected, otherwise the
  built-in browser, which is signed in to GitHub): open
  `https://github.com/alexanderchuranov/Metaresc/compare/master...<branch>?expand=1&title=<urlencoded>&body=<urlencoded>`
  and click "Create pull request". GitHub rejects a duplicate PR for the same
  branch, so if the push output's `pull/new` link was already used, the PR exists
  and a second submit fails harmlessly.
- Pushing and creating a PR are outward-facing. Do them only when asked.
