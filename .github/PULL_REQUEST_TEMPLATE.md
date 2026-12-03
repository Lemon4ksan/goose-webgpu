## Description

Provide a concise summary of the change and its rationale. Link any related
issues or WebGPU / wgpu-native C API references below.

Fixes # (issue)

## Type of change

- [ ] Bug fix (non-breaking change which fixes an issue)
- [ ] New feature (non-breaking change which adds functionality)
- [ ] Breaking change (fix or feature that breaks backwards compatibility)
- [ ] Performance improvement
- [ ] Refactoring (no functional changes)
- [ ] Documentation update

## Checklist

- [ ] Typecheck passes (`just check`)
- [ ] C11 shims compile cleanly under `-std=c11 -O2 -Wall -Wextra -Werror` (`just shims`)
- [ ] WebGPU ABI, struct layouts, and generated constants match `webgpu.h` + `wgpu.h` (`just verify-abi` and `just gen-constants-check`)
- [ ] Native LIT suites pass (`just test`)
- [ ] Static quality gates pass (`goose-lit sloc . --smells --include-tests` reports 0 smells and `goose-lit crap . --threshold 25.0` reports 0 panic hazards)
- [ ] Modified `.goose` files are formatted (`just fmt-check`) and Python tools pass `ruff check tools/`
- [ ] Commits follow Conventional Commits (`feat:`, `fix:`, `refactor:`, `perf:`, `chore:`) with a linear Git history
- [ ] SPDX Apache-2.0 and Copyright headers are present in all source files (`just license-check`)

## How has this been tested?

```bash
just verify-abi
just gen-constants-check
just check
just shims
just test
just license-check
```
