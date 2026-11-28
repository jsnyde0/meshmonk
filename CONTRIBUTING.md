# Contributing to MeshMonk

## Development Setup

```bash
# Clone the repo
git clone https://github.com/jsnyde0/meshmonk.git
cd meshmonk

# Install dev dependencies (requires uv)
uv pip install -e ".[dev]" --no-build-isolation
```

## Pre-commit

Install and activate the pre-commit hooks:

```bash
pre-commit install
pre-commit run --all-files  # run against all files once
```

The hooks enforce:
- Python lint and format via `ruff`
- C++ formatting via `clang-format-16` (LLVM style)
- CMake formatting via `cmake-format`
- YAML validity and trailing whitespace cleanup

## Building

```bash
# Configure
cmake -S . -B build -DCMAKE_CXX_STANDARD=20

# Build the C++ library
cmake --build build --target meshmonk_lib

# Build Python wheel (non-editable)
uv pip install .
```

## Testing

```bash
pytest
```

### C++ unit tests (gtest)

Focused unit tests for the core classes (`RigidTransformer`,
`ViscoElasticTransformer`, `Downsampler`, `CorrespondenceFilter`,
`InlierDetector`) live in `tests/cpp/`. They are opt-in via
`MESHMONK_BUILD_TESTS` (default `OFF`), so the wheel/Python build is unchanged.

```bash
# nanobind must be importable by the configured Python (the root CMakeLists
# requires it): e.g. `uv pip install "nanobind<3"` in your venv.
cmake -S . -B build-cpptest -DMESHMONK_BUILD_TESTS=ON
cmake --build build-cpptest -j8 --target meshmonk_cpp_tests
ctest --test-dir build-cpptest --output-on-failure
```

GoogleTest is taken from the system (`find_package(GTest)`, e.g.
`apt install libgtest-dev` / `pacman -S gtest`); only if none is found does
CMake fetch a pinned release. CI runs this as the `cpp-tests` job on Ubuntu.
