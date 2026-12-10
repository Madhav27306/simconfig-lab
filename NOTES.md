# Design notes

These notes explain the main trade-offs in SimConfig Lab. Each section states the choice, the reason, and the cost.

## Protocol Buffers as the schema

**Choice.** The config schema is one proto3 file, `proto/simconfig/v1/scenario.proto`. Files can be text format or proto3 JSON.

**Why.** Protobuf gives a typed schema, generated C++ accessors, two text encodings from one definition, and a versioned package (`simconfig.v1`). Text format supports comments, which matters for hand-edited scenario files. JSON support costs one extra parse call.

**Cost.** Protobuf is a heavy build dependency, and text format errors come from the protobuf parser, so their wording is less friendly than the validator messages. YAML would be more familiar to some users, but it would need a separate schema layer.

## `optional` on every scalar

**Choice.** Every scalar field is proto3 `optional`.

**Why.** Layering depends on presence. With plain proto3 scalars, an overlay cannot set a value to `0` or `false`, because the merge cannot tell that apart from "not set". The validator also uses presence: rain with precipitation explicitly `0` is a conflict, while rain with precipitation unset is accepted.

**Cost.** Accessors need `has_*()` checks everywhere, and the generated code is slightly larger.

## Custom merge instead of `MergeFrom`

**Choice.** `src/merge.cpp` merges documents by hand.

**Why.** `Message::MergeFrom` appends repeated fields. That would duplicate an actor that a scenario only wants to tweak. The custom merge matches actors, routes, sensor sets, and sensors by `id`, so an overlay can change one field of one sensor.

**Cost.** Adding a schema field means updating the merge and provenance code. The provenance layer checks every resolved leaf against the recorded value and reports an `internal:` error on a mismatch, so a forgotten field fails in tests instead of silently losing provenance.

## Waypoints replace instead of merge

**Choice.** If an overlay route lists waypoints, they replace the whole list.

**Why.** Waypoints have no ids, and merging by index is a frequent source of half-edited paths. Replacing the list makes the overlay say exactly which path it wants. Provenance for the whole list moves to that layer.

**Cost.** Changing one waypoint means restating the route's full list.

## Three named layers

**Choice.** Resolution has exactly three precedence levels: base, scenario, and local. `extends` chains feed the base layer.

**Why.** Named layers make `inspect` output useful: `(local: local.textproto)` tells a reader that a value came from a desk override and not from a shared file. A local layer that is not committed is a common pattern for tuning a scenario without editing it.

**Cost.** Arbitrary N-layer stacks are expressed with `extends`, and every file in that chain reports as `base`. The file name in each provenance entry still identifies the exact source.

## Provenance at leaf granularity

**Choice.** Provenance is recorded per leaf path, such as `scenario.sensor_sets[ego_rig].sensors[front_camera].horizontal_fov_deg`.

**Why.** Leaf paths are stable, readable, and keyed by id instead of list position, so they stay the same when an overlay adds an actor. `diff` reuses the same leaf collection, so `inspect` and `diff` always agree on paths and value formatting.

**Cost.** Output for a full scenario is long. A reader filters it with `grep`, which works well because the format is one leaf per line.

## Deterministic, coded diagnostics

**Choice.** Each validation finding is `code: detail`, such as `ref.unknown_route: actor "ego" references unknown route "missing"`. Report order is fixed by the validator's traversal order.

**Why.** Stable codes let tests and CI scripts match on the prefix while the detail stays readable. A fixed order means a golden test can compare the full error list, and two runs on the same input always print the same output. The validator reports every problem it finds instead of stopping at the first one, so one run shows everything to fix.

**Cost.** Reordering checks changes output and breaks golden tests. That is intended: a change in output order should be a deliberate, reviewed change.

## What counts as an override conflict

**Choice.** `conflict.type` fires only when a higher layer changes an actor or sensor type that a lower layer set. Other overrides pass.

**Why.** Overrides are the whole point of layering. The samples change speed, visibility, weather, and friction on purpose. Flagging every override would make the validator useless. A type change is different: it reinterprets everything else on the object. A camera that becomes a lidar keeps the camera's resolution, and a vehicle that becomes a pedestrian keeps a vehicle route. That is almost always a copy-paste mistake.

Weather and sensor-field rules (`semantic.*`) check the resolved result instead of the overlay, so they catch conflicts that only exist after merging, such as a scenario that sets rain on top of a base with precipitation `0`.

The conflict message cites the file that originally set the type, not the most recent file in the chain. Restating the same type in an overlay is accepted and does not change the cited source.

**Cost.** Type tracking runs alongside the merge, so the loader and the layer resolver both thread a tracker through their recursion. Conflicts are collected during the merge and reported after the resolved-document checks. That keeps a mid-chain conflict from aborting the merge and hiding later findings.

## Range bounds

**Choice.** Ranges are fixed constants in `src/validate.cpp`, for example friction in [0, 2], speed in [0, 200] m/s, and sensor range in (0, 5000] m.

**Why.** The bounds catch unit mistakes, such as km/h entered as m/s or degrees entered as radians, and typos, while accepting realistic scenarios. A test sets fields to their inclusive limits to confirm the bounds accept them.

**Cost.** The bounds are opinions, and some specialised simulations will want wider ones. Moving them into a config or making them per-map is a reasonable follow-up.

## Two kinds of duplicate-id check

**Choice.** Duplicate ids inside one file are reported per file, before merging. Duplicates in the resolved document are reported by the validator as `schema.duplicate_*`.

**Why.** Merging by id would hide a duplicate inside a single file, because the second entry would just override the first. Checking each file first catches that and names the file. The resolved-document check covers documents built in code and passed to `ValidateDocument`.

**Cost.** Two code paths report similar errors with different prefixes.

## Library returns results, CLI owns I/O

**Choice.** Library calls return result structs with `errors` lists. Only `apps/simcfg/main.cpp` prints or sets exit codes.

**Why.** Other tools can embed the library without it writing to their stdout or exiting their process. Tests call the library directly, and a separate set of CLI tests checks exit codes and stream contents by running the real binary.

**Cost.** The CLI repeats some argument parsing across commands.

## Vendored GoogleTest

**Choice.** CMake always downloads GoogleTest 1.15.2 with a pinned SHA-256 hash. It does not use `find_package(GTest)`.

**Why.** A system or Conda GoogleTest can configure successfully and then fail at runtime because a shared library is missing from the rpath. A pinned, statically linked copy builds the same way on every machine. Protobuf stays a system package so that `protoc` and `libprotobuf` always come from the same install.

**Cost.** The first configure needs network access.

## Not in scope

- Schema migrations between versions. Only `schema_version: "1"` is accepted.
- Writing resolved configs back to disk.
- Expressions, variables, or templating inside configs.
- Physical plausibility checks between objects, such as two actors starting at the same position.
