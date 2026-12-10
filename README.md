# SimConfig Lab

C++17 library and `simcfg` CLI for simulation scenario configuration.

Phase 1 is the schema, samples, and a loader that resolves an `extends` chain into a summary. Phase 2 adds base, scenario, and local layers with per-value provenance. Phase 3 adds field diffs and a Graphviz dependency graph. Later phases are not in this tree yet.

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
./build/simcfg inspect --base samples/base.textproto \
  --scenario samples/urban_cut_in.textproto \
  --local samples/local.textproto
./build/simcfg diff samples/base.textproto samples/urban_cut_in.textproto
./build/simcfg graph samples/urban_cut_in.textproto
```

## Layout

- `proto/simconfig/v1/scenario.proto` — actors, routes, sensor sets, and environment
- `include/simconfig/` — public loader and summary API
- `src/` — parse, merge, validate, and summary implementation
- `apps/simcfg/` — CLI entry point
- `samples/` — base, the `urban_cut_in` scenario, and a local override
- `tests/` — GoogleTest coverage for load, layering, diff, and graph output

## Config files

Documents are Protocol Buffer text format (`.textproto`, `.pbtxt`) or proto3 JSON (`.json`). JSON field names are camelCase (`durationS`, `mapName`). A document may set `extends` to a relative path. The loader merges that base underneath the overlay:

- Present scalar fields replace the base value.
- Actors, routes, and sensor sets merge by `id`.
- Waypoints on an overlay route replace that route's waypoints.

The resolved document must have a positive duration and timestep, a map name, unique ids, and route and actor references that point at defined objects.

`summary` follows `extends` only. `inspect` resolves three layers, lowest precedence first: base, scenario, local. With explicit `--base` and `--scenario` flags, `extends` inside those files is not followed again. `simcfg inspect <scenario>` uses that file's `extends` chain as the base layer and its `local` field when `--local` is omitted. Each leaf in the inspect report names the layer and file that supplied the winning value. Replacing a route's waypoints replaces provenance for that whole list. An empty `route_id` clears the reference.

`diff` resolves each file the same way as `summary` and lists removed, changed, and added leaves with the old and new values. `graph` prints Graphviz DOT for the file chain (`extends`, `local`) and for actor route references and sensor-set attachments.

## CLI

```text
simcfg summary <config.textproto|config.json>
simcfg <config.textproto|config.json>
simcfg inspect --base <base> --scenario <scenario> [--local <local>]
simcfg inspect <scenario> [--local <local>]
simcfg diff <before> <after>
simcfg graph <config> [--local <local>]
```

Exit codes: `0` success, `1` parse or validation error, `2` usage error.
