# SimConfig Lab

C++17 library and `simcfg` CLI for simulation scenario configuration.

Phase 1 is the scaffold and schema: a protobuf scenario document, sample configs, and a loader that resolves an `extends` chain into a human-readable summary. Later phases are not in this tree yet.

## Dependencies

- CMake 3.24 or newer
- A C++17 compiler
- Protocol Buffers (`protoc` and `libprotobuf`). On macOS: `brew install protobuf`
- GoogleTest 1.15.2, fetched by CMake at configure time. Protocol Buffers stays a system package so the build uses the same `protoc` that generated the sources.

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/simcfg summary samples/urban_cut_in.textproto
```

## Layout

- `proto/simconfig/v1/scenario.proto` — actors, routes, sensor sets, and environment
- `include/simconfig/` — public loader and summary API
- `src/` — parse, merge, validate, and summary implementation
- `apps/simcfg/` — CLI entry point
- `samples/` — `base.textproto` and the `urban_cut_in` scenario that extends it
- `tests/` — GoogleTest coverage for load, merge, validation, and summary text

## Config files

Documents are Protocol Buffer text format (`.textproto`, `.pbtxt`) or proto3 JSON (`.json`). JSON field names are camelCase (`durationS`, `mapName`). A document may set `extends` to a relative path. The loader merges that base underneath the overlay:

- Present scalar fields replace the base value.
- Actors, routes, and sensor sets merge by `id`.
- Waypoints on an overlay route replace that route's waypoints.

The resolved document must have a positive duration and timestep, a map name, unique ids, and route and actor references that point at defined objects.

## CLI

```text
simcfg summary <config.textproto|config.json>
simcfg <config.textproto|config.json>
```

Exit codes: `0` success, `1` parse or validation error, `2` usage error.
