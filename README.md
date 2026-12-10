# SimConfig Lab

C++17 library and `simcfg` CLI for simulation scenario configuration.

Phase 1 is the schema, samples, and a loader that resolves an `extends` chain into a summary. Phase 2 adds base, scenario, and local layers with per-value provenance. Phase 3 adds field diffs and a Graphviz dependency graph. Phase 4 adds deterministic schema, range, reference, and semantic validators, including actor and sensor type conflicts across layers. Later phases are not in this tree yet.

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
./build/simcfg validate samples/urban_cut_in.textproto
```

## Layout

- `proto/simconfig/v1/scenario.proto` — actors, routes, sensor sets, and environment
- `include/simconfig/` — public loader, summary, and validation API
- `src/` — parse, merge, validate, and summary implementation
- `apps/simcfg/` — CLI entry point
- `samples/` — base, the `urban_cut_in` scenario, and a local override
- `tests/` — GoogleTest coverage for load, layering, diff, graph, and validation

## Config files

Documents are Protocol Buffer text format (`.textproto`, `.pbtxt`) or proto3 JSON (`.json`). JSON field names are camelCase (`durationS`, `mapName`). A document may set `extends` to a relative path. The loader merges that base underneath the overlay:

- Present scalar fields replace the base value.
- Actors, routes, and sensor sets merge by `id`.
- Waypoints on an overlay route replace that route's waypoints.

The resolved document must use schema version `"1"`, a positive duration and timestep, a map name, unique ids, and route and actor references that point at defined objects. Numeric fields have fixed ranges. Rain and snow require precipitation above zero; any other weather is incompatible with precipitation above zero. Camera, lidar, radar, IMU, and GNSS sensors only keep the fields that belong to that type. Changing an actor type or a sensor type in a higher layer is a conflict. A speed or visibility override is not. `simcfg validate` prints `valid` on success and writes one `code: detail` diagnostic per line to stderr on failure, then exits non-zero.

`summary` follows `extends` only. `inspect` resolves three layers, lowest precedence first: base, scenario, local. With explicit `--base` and `--scenario` flags, `extends` inside those files is not followed again. `simcfg inspect <scenario>` uses that file's `extends` chain as the base layer and its `local` field when `--local` is omitted. Each leaf in the inspect report names the layer and file that supplied the winning value. Replacing a route's waypoints replaces provenance for that whole list. An empty `route_id` clears the reference.

`diff` resolves each file the same way as `summary` and lists removed, changed, and added leaves with the old and new values. `graph` prints Graphviz DOT for the file chain (`extends`, `local`) and for actor route references and sensor-set attachments. `validate <file>` follows `extends` and ignores `local` unless `--local` is set. `validate --base --scenario` checks the explicit layer stack, including type changes.

## CLI

```text
simcfg summary <config.textproto|config.json>
simcfg <config.textproto|config.json>
simcfg inspect --base <base> --scenario <scenario> [--local <local>]
simcfg inspect <scenario> [--local <local>]
simcfg diff <before> <after>
simcfg graph <config> [--local <local>]
simcfg validate <config> [--local <local>]
simcfg validate --base <base> --scenario <scenario> [--local <local>]
```

Exit codes: `0` success, `1` parse or validation error, `2` usage error. Validation failures are exit code `1` even when the files parsed.
