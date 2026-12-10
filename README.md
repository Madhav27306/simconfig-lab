# SimConfig Lab

SimConfig Lab is a C++17 library and command-line tool for layered simulation scenario configs. It loads Protocol Buffer scenario files, merges a base, a scenario, and a local override, and records which file set each value. It can also diff two configs, export a Graphviz dependency graph, and validate a config with deterministic error codes.

The CLI is `simcfg`. Every command is also a library call, so other tools can embed the same logic.

```text
simcfg summary   what does this scenario resolve to?
simcfg inspect   where did each effective value come from?
simcfg diff      what changed between two configs?
simcfg graph     which files and objects depend on each other?
simcfg validate  is this config safe to run?
```

## Quick start

Dependencies: CMake 3.24 or newer, a C++17 compiler, and Protocol Buffers (`protoc` and `libprotobuf`). On macOS, run `brew install protobuf cmake ninja`. CMake downloads GoogleTest 1.15.2 at configure time and checks its SHA-256 hash.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure

./build/simcfg validate samples/urban_cut_in.textproto
```

The suite has 53 tests: 48 GoogleTest cases and 5 CLI smoke tests run by CTest.

## Architecture

```mermaid
flowchart LR
  files["textproto / JSON files"] --> io["document_io<br/>parse + per-file id checks"]
  io --> load["loader<br/>follow extends"]
  io --> layers["layers<br/>base → scenario → local"]
  load --> merge["merge<br/>by id, scalar presence"]
  layers --> merge
  layers --> prov["provenance<br/>leaf path → layer + file"]
  merge --> validate["validate<br/>schema, range, ref,<br/>semantic, type conflicts"]
  load --> summary["summary"]
  load --> diff["diff"]
  load --> graph["graph (DOT)"]
  prov --> inspect["inspect"]
  validate --> cli["simcfg"]
  summary --> cli
  diff --> cli
  graph --> cli
  inspect --> cli
```

| Layer | Files | Role |
| --- | --- | --- |
| Schema | `proto/simconfig/v1/scenario.proto` | Scenario, environment, actors, routes, sensor sets. Every scalar is `optional` so a missing field and an explicit zero stay distinct. |
| Public API | `include/simconfig/*.hpp` | `LoadFile`, `ResolveLayers`, `ResolveScenario`, `DiffFiles`, `GraphFile`, `ValidateFile`, `ValidateLayers`, and the formatters. |
| Core | `src/` | Parsing, merging, provenance, validation, and output formatting. Internal headers stay in `src/`. |
| CLI | `apps/simcfg/main.cpp` | Argument parsing and exit codes only. |
| Tests | `tests/` | GoogleTest suites per module plus CLI exit-code tests. |

Results return values and error lists. The library does not throw, print, or exit. The CLI decides what goes to stdout and stderr and which exit code to use.

### Merge rules

Layers apply lowest precedence first. For each overlay:

- A scalar that is present in the overlay replaces the lower value.
- Actors, routes, sensor sets, and sensors merge by `id`. A new id is appended.
- Waypoints on an overlay route replace that route's whole waypoint list.
- An empty `route_id` or `attached_actor_id` clears the reference.

`extends` is a relative path resolved against the file that contains it. Cycles, chains deeper than 8 files, and absolute paths are errors.

## Example outputs

Every output below comes from the checked-in samples, except the failing `validate` example, which uses the file shown with it.

### inspect: provenance per value

`inspect` prints every effective leaf with the layer and file that set it. This excerpt shows all three layers contributing to the same scenario:

```console
$ simcfg inspect --base samples/base.textproto \
    --scenario samples/urban_cut_in.textproto --local samples/local.textproto
Layers
  base: base.textproto
  scenario: urban_cut_in.textproto
  local: local.textproto

schema_version = "1" (scenario: urban_cut_in.textproto)
scenario.id = "urban_cut_in" (scenario: urban_cut_in.textproto)
scenario.duration_s = 18 (scenario: urban_cut_in.textproto)
scenario.timestep_s = 0.05 (base: base.textproto)
scenario.environment.map_name = "synthetic_grid" (base: base.textproto)
scenario.environment.weather = rain (scenario: urban_cut_in.textproto)
scenario.environment.visibility_m = 80 (local: local.textproto)
scenario.environment.precipitation_mm_per_h = 8 (scenario: urban_cut_in.textproto)
scenario.actors[ego].type = vehicle (base: base.textproto)
scenario.actors[ego].initial_speed_mps = 6 (local: local.textproto)
scenario.actors[cut_in].route_id = "cut_in_path" (scenario: urban_cut_in.textproto)
scenario.sensor_sets[ego_rig].sensors[front_camera].horizontal_fov_deg = 90 (base: base.textproto)
...
```

`simcfg inspect samples/urban_cut_in.textproto` gives the same layering. It uses the file's `extends` chain as the base layer and its `local` field when `--local` is omitted.

### diff: field-level changes

`diff` resolves both files and lists removed, then changed, then added leaves, each group sorted by path. Excerpt:

```console
$ simcfg diff samples/base.textproto samples/urban_cut_in.textproto
0 removed, 10 changed, 28 added
changed scenario.actors[ego].initial_speed_mps
  old: 8
  new: 10
changed scenario.environment.friction_coefficient
  old: 0.8
  new: 0.6
changed scenario.environment.weather
  old: clear
  new: rain
added scenario.actors[cut_in].type
  new: vehicle
added scenario.routes[cut_in_path].waypoints[1].heading_deg
  new: -8
...
```

Identical configs print `no differences`. A diff exits `0` whether or not the configs differ.

### graph: Graphviz dependency graph

```console
$ simcfg graph samples/urban_cut_in.textproto --local samples/local.textproto
digraph simconfig {
  rankdir=LR;
  "file:base.textproto" [label="base.textproto", shape=note];
  "file:urban_cut_in.textproto" [label="urban_cut_in.textproto", shape=note];
  "file:local.textproto" [label="local.textproto", shape=note];
  "actor:ego" [label="actor ego", shape=box];
  "actor:cut_in" [label="actor cut_in", shape=box];
  "route:ego_lane" [label="route ego_lane", shape=box];
  "route:cut_in_path" [label="route cut_in_path", shape=box];
  "sensor_set:ego_rig" [label="sensor set ego_rig", shape=box];
  "file:urban_cut_in.textproto" -> "file:base.textproto" [label="extends"];
  "file:urban_cut_in.textproto" -> "file:local.textproto" [label="local"];
  "actor:ego" -> "route:ego_lane" [label="route"];
  "actor:cut_in" -> "route:cut_in_path" [label="route"];
  "sensor_set:ego_rig" -> "actor:ego" [label="attached"];
}
```

Render it with `simcfg graph samples/urban_cut_in.textproto | dot -Tsvg > graph.svg`.

### validate: deterministic diagnostics

A valid config prints `valid` and exits `0`:

```console
$ simcfg validate samples/urban_cut_in.textproto
valid
$ echo $?
0
```

This scenario extends `base.textproto` and breaks one rule from each validator family:

```textproto
schema_version: "1"
extends: "base.textproto"
scenario {
  id: "bad_fog"
  name: "Foggy pedestrian"
  environment {
    weather: WEATHER_FOG
    precipitation_mm_per_h: 3
    friction_coefficient: 2.5
  }
  actors { id: "ego" type: ACTOR_TYPE_PEDESTRIAN route_id: "sidewalk" }
  sensor_sets {
    id: "ego_rig"
    sensors { id: "roof_lidar" horizontal_fov_deg: 360 }
  }
}
```

```console
$ simcfg validate bad_fog.textproto
range.friction: environment.friction_coefficient must be in [0, 2]
semantic.weather: weather fog is incompatible with precipitation_mm_per_h 3
ref.unknown_route: actor "ego" references unknown route "sidewalk"
semantic.sensor_field: sensor "roof_lidar" field horizontal_fov_deg is incompatible with type lidar
conflict.type: actor "ego" type changed from vehicle in "base.textproto" to pedestrian in "bad_fog.textproto"
$ echo $?
1
```

Diagnostics go to stderr, one per line, as `code: detail`. The order is fixed, so tests and CI scripts can match exact lines.

## Validation rules

| Code prefix | What it checks |
| --- | --- |
| `schema.*` | Schema version `"1"`; required scenario id, name, and map name; ids present and unique; actor and sensor types set; at least two waypoints per route, each with a position. |
| `range.*` | Duration in (0, 86400] s and timestep in (0, duration]; time of day, visibility, precipitation, temperature, wind, gravity, and friction; actor and waypoint speed in [0, 200] m/s and heading in [-180, 180]°; sensor rate, field of view, range, resolution, and channels. |
| `ref.*` | `actor.route_id` names a route and `sensor_set.attached_actor_id` names an actor. |
| `semantic.*` | Precipitation above zero requires rain or snow, and rain or snow with precipitation set to zero is a conflict. Unset precipitation is accepted. Sensors only carry fields for their type: camera (fov, range, resolution), lidar (range, channels), radar (fov, range), IMU and GNSS (none). |
| `conflict.type` | A higher layer changed an actor or sensor type that a lower layer set. Overriding a speed, visibility, or any other value is a normal override and passes. |

Duplicate ids inside one file are reported before merging, prefixed with that file's path, for example `configs/scenario.textproto: duplicate actor id "ego"`. Report order is schema and required fields, scenario timing, environment, weather, actors, routes, route references, sensor sets, then type conflicts in the order the layers were applied.

## CLI reference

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

| Exit code | Meaning |
| --- | --- |
| `0` | Success. `validate` printed `valid`. |
| `1` | A file could not be read or parsed, or validation failed. |
| `2` | Usage error. |

`summary`, `diff`, `graph`, and `validate <config>` follow `extends` and ignore the `local` field. `graph --local` and `validate --local` add a local layer. With explicit `--base` and `--scenario`, `inspect` and `validate` use those two files as given and do not follow `extends` inside them.

## Config files

Configs are Protocol Buffer text format (`.textproto`, `.pbtxt`) or proto3 JSON (`.json`). JSON uses camelCase field names (`durationS`, `mapName`), and a JSON file can extend a textproto file.

```textproto
# samples/local.textproto: highest precedence, only the fields it changes
scenario {
  environment { visibility_m: 80 }
  actors { id: "ego" initial_speed_mps: 6 }
}
```

The `samples/` directory has a base urban map with an ego vehicle and four-sensor rig, a rainy cut-in scenario that extends it, and the local override above.

## Library use

```cpp
#include "simconfig/layers.hpp"
#include "simconfig/validate.hpp"

const simconfig::ValidationResult check = simconfig::ValidateLayers(
    "samples/base.textproto", "samples/urban_cut_in.textproto",
    "samples/local.textproto");
for (const simconfig::Diagnostic& d : check.diagnostics) {
  // d.code == "ref.unknown_route", d.detail == "actor \"ego\" references ..."
}

const simconfig::LayeredResult layered = simconfig::ResolveLayers(
    "samples/base.textproto", "samples/urban_cut_in.textproto",
    "samples/local.textproto");
for (const simconfig::FieldProvenance& field : layered.fields) {
  // field.path, field.value, field.layer, field.source
}
```

Link against the `simconfig::simconfig` CMake target.

## Repository layout

```text
proto/simconfig/v1/scenario.proto  schema
include/simconfig/                 public API
src/                               implementation and internal headers
apps/simcfg/                       CLI
samples/                           base, scenario, and local configs
tests/                             GoogleTest suites and CTest CLI checks
NOTES.md                           design trade-offs
```

See [NOTES.md](NOTES.md) for the reasoning behind the main design choices.
