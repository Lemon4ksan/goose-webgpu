# Contributing to goose-webgpu

Thank you for contributing to `goose-webgpu`.

## Setup

1. Install the [Goose](https://github.com/aardappel/goose) compiler (`v2026.4+`), [goose-lit](https://github.com/Lemon4ksan/goose-lit) (`v0.1.0+`), Python 3.11+, Ruff, `just`, and a C11 compiler (`gcc` or `clang`).
2. Enable the repository Git hooks:

```bash
git config core.hooksPath .githooks
```

3. Fetch the pinned `wgpu-native v29.0.1.1` binary and headers:

```bash
python tools/fetch_wgpu.py
```

## Verification before opening a pull request

Run the full check suite:

```bash
just license-check
just lint
just fmt-check
just gen-constants-check
just verify-abi
just shims
just check
just sloc
just crap
just example
just test
```

## Conventions

- Commits must follow Conventional Commits (`feat:`, `fix:`, `refactor:`, `perf:`, `docs:`, `chore:`) with a linear Git history (no merge commits).
- Every source file must carry the Apache-2.0 SPDX header (`just license-check`).
- C11 shims in `shim/*.c` must compile with zero warnings under `-std=c11 -O2 -Wall -Wextra -Werror` on GCC and Clang without external WebGPU SDK headers, and pass `python tools/fetch_wgpu.py --verify-abi`.
- Do not edit `wgpu/constants.goose` manually; regenerate it with `python tools/gen_constants.py`.
- Keep `goose-lit sloc . --smells --include-tests` at 0 smells and `goose-lit crap . --threshold 25.0` at 0 panic hazards.
