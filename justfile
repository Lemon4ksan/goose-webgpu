# Task runner recipes for goose-webgpu

set windows-shell := ["powershell.exe", "-NoLogo", "-ExecutionPolicy", "Bypass", "-Command"]

# List available recipes
default:
    @just --list

# Typecheck package entry, example, and test suites
check target=".":
    goose check webgpu.goose
    goose check examples/compute_demo.goose
    goose-lit check "{{ target }}"

# Run LIT test suites
test pattern="tests":
    goose-lit "{{ pattern }}"

# Run static complexity radar
crap target="." threshold="25.0":
    goose-lit crap "{{ target }}" --threshold {{ threshold }}

# Run SLOC and Goose-native smell scan
sloc target=".":
    goose-lit sloc "{{ target }}" --smells --include-tests

# Format all Goose source files
fmt:
    goose format .
    goose format examples/compute_demo.goose

# Verify Goose source formatting without modifying files
fmt-check:
    goose format --check .
    goose format --check examples/compute_demo.goose

# Verify Apache-2.0 SPDX license headers
license-check:
    python tools/licensing.py --check

# Fetch pinned wgpu-native v29.0.1.1 shared binary and headers
fetch-wgpu:
    python tools/fetch_wgpu.py

# Verify C11 shims ABI and struct layouts against vendor/wgpu/include/webgpu/wgpu.h
verify-abi:
    python tools/fetch_wgpu.py --verify-abi

# Regenerate wgpu/constants.goose from webgpu.h + wgpu.h
gen-constants:
    python tools/gen_constants.py

# Verify wgpu/constants.goose is up to date
gen-constants-check:
    python tools/gen_constants.py --check

# Lint Python tooling with Ruff
lint:
    ruff check tools/

# Build and run the standalone WGSL compute shader example
[unix]
example:
    mkdir -p bin
    goose build --cc gcc -O2 -o bin/compute_demo examples/compute_demo.goose
    ./bin/compute_demo

[windows]
example:
    New-Item -ItemType Directory -Force bin | Out-Null
    goose build --cc gcc -O2 -o bin/compute_demo.exe examples/compute_demo.goose
    .\bin\compute_demo.exe

# Compile all C11 bridge shims with strict warning flags
[unix]
shims:
    for f in shim/wgpu_bridge.c shim/wgpu_pipelines.c shim/wgpu_commands.c; do \
        gcc -std=c11 -O2 -Wall -Wextra -Werror -c "$f" -o /tmp/goose_webgpu_shim.o; \
    done
    rm -f /tmp/goose_webgpu_shim.o

[windows]
shims:
    foreach ($f in @('shim/wgpu_bridge.c','shim/wgpu_pipelines.c','shim/wgpu_commands.c')) { gcc -std=c11 -O2 -Wall -Wextra -Werror -c $f -o "$env:TEMP\goose_webgpu_shim.o"; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE } }
    Remove-Item -Force -ErrorAction SilentlyContinue "$env:TEMP\goose_webgpu_shim.o"
