# Icarus-Protocol

Protocol v2: the packets clients and cores send each other, defined once as a
protobuf schema, and a codec that turns them into bytes and back. ReIcarus
(the Game and the Bot) and Icarus-Server both build it from source, pinned to
a commit.

One static library, `IcarusProtocol` (alias `Icarus::Protocol`), holds the
code protoc generates from the schema and the codec. It links the full
protobuf runtime (v36.2) on abseil 20250512.1.

## Layout

| Path | What |
|---|---|
| `proto/icarus/protocol/` | The schema: `common.proto` (value types both directions share), `options.proto` (the custom options the packet files use), `client.proto` (client packets), `server.proto` (server packets) |
| `include/icarus/protocol/Codec.h` | The codec |
| `src/` | The codec's code |
| `tests/` | doctest tests, built only when this repo is the top-level project. `tests/proto/` holds a schema of the tests' own, for kinds of field no slice client packet has |
| `fuzz/` | The libFuzzer targets, one per `Decode` overload, and the corpus replay that runs their harness without libFuzzer. `fuzz/corpus/` holds the committed corpus |
| `cmake/deps/` | One file per dependency, each pinned to a commit |
| `CMakePresets.json` | The presets and the `check` workflow |

protoc generates the C++ code at build time into `<build>/generated/`, so
generated files are never committed. Include them as
`<icarus/protocol/client.pb.h>`, `<icarus/protocol/server.pb.h>` and
`<icarus/protocol/options.pb.h>`, which holds the `Phase` enum. The build also
writes `<icarus/protocol/Version.h>` there (see Schema). `Codec.h` includes
all four, and the two packet headers include `<icarus/protocol/common.pb.h>`.

## Build

The presets use clang-cl from Visual Studio 2026, and `msvc` uses its cl.exe,
so run them from a VS 2026 developer shell (x64), where `VCINSTALLDIR` is set.

| Preset | What |
|---|---|
| `ninja` (configure, build, test) | Ninja Multi-Config in `build/ninja`, with the configurations Debug, Release and Asan. The build and test presets use Debug |
| `msvc` (configure, build, test) | Ninja Multi-Config in `build/msvc` with cl.exe, the server's compiler, Debug and Release. The build and test presets use Debug |
| `msvc-release` (build, test) | The Release configuration of the `msvc` tree |
| `asan` (build, test) | The Asan configuration of the `ninja` tree: Release with AddressSanitizer on every target, protobuf and abseil included |
| `vs2026` (configure, build) | A Visual Studio 2026 solution in `build/vs2026`, ClangCL toolset, Debug and Release |
| `fuzz` (configure, build) | Ninja Multi-Config in `build/fuzz`, Release only, with the two libFuzzer targets and every target instrumented for libFuzzer and AddressSanitizer on the static CRT |

```
cmake --preset ninja
cmake --build --preset ninja
ctest --preset ninja
cmake --build --preset asan
ctest --preset asan
```

The standalone build is C++17. Our own targets build with `/W4` and warnings
as errors (`-Wall -Wextra` elsewhere); the generated code also gets
`-Wno-invalid-offsetof`, since protobuf's parse tables take the offset of
fields in classes that aren't standard-layout, and under cl.exe `/wd4100` and
`/wd4267`, since its parse functions leave parameters unused and a packed field
passes a `size_t` as an `int`. Dependencies keep their own flags.

## The `check` workflow

```
cmake --workflow --preset check
cmake --workflow --preset check-msvc
```

The two are this repo's gate, since no remote CI runs. `check` configures the
`ninja` tree, builds and tests Debug, then builds and tests Asan. A CMake
workflow uses a single configure preset for all its steps, which is why the
ASan build is a configuration of the `ninja` tree rather than a tree of its
own, and why cl.exe needs `check-msvc`, which configures the `msvc` tree, then
builds and tests Debug and Release, as the server builds both. The server builds with cl.exe, which warns where clang-cl doesn't,
and our targets turn warnings into errors. Both need nothing but a VS 2026
developer shell and network access for the first download.

The tree builds as C++17, as the server builds it, and each build also
compiles the library and its generated code as C++20, as ReIcarus builds
them: `IcarusProtocol.Cxx20` holds those objects, and nothing links them.

Each doctest test case is one CTest test, labelled with its doctest test
suite. Every case belongs to the suite `unit`, and the build fails on a case
outside it. `IcarusProtocol.Replay: the fuzz corpus replays` runs in both
legs too: it runs every committed fuzz input through the same harness the
libFuzzer targets run (see Fuzzing).

## Fuzzing

Both `Decode` overloads are fuzzed. The `fuzz` preset configures a tree in
`build/fuzz` that instruments every target for libFuzzer and
AddressSanitizer, protobuf and abseil included, on the static CRT:

```
cmake --preset fuzz
cmake --build --preset fuzz
```

`IcarusProtocol.FuzzClientDecode` decodes a client packet and, when the
decode completes, gates it with `Accepts` in every phase and prints it with
`ToText`; `IcarusProtocol.FuzzServerDecode` decodes a server packet. Both
run the harness in `fuzz/Harness.h`, which `IcarusProtocol.Replay` runs
too, so a finding replays in `check` once it is in the corpus.

The corpus is committed, one directory per direction under `fuzz/corpus/`.
Each packet's encoding from the round-trip test seeds it; a unit case fails
when a seed goes stale, and running it with `ICARUS_PROTOCOL_UPDATE_CORPUS`
set rewrites the seeds. Seeds named after what they hold, such as
`client/credentials_nul`, are packets `Decode` refuses, written by hand so
the fuzzer starts next to that rule too; the update leaves them alone.

A short run of each target, about a minute, belongs in a ticket that touches
the codec or the schema. libFuzzer writes the inputs it keeps into the
corpus directory it is given, so give it a copy of the committed one, with
`-artifact_prefix` keeping what it finds out of the source tree:

```
robocopy fuzz\corpus %TEMP%\icarus-fuzz\corpus /E
build\fuzz\fuzz\Release\IcarusProtocol.FuzzClientDecode.exe -max_total_time=60 -artifact_prefix=%TEMP%\icarus-fuzz\ %TEMP%\icarus-fuzz\corpus\client
build\fuzz\fuzz\Release\IcarusProtocol.FuzzServerDecode.exe -max_total_time=60 -artifact_prefix=%TEMP%\icarus-fuzz\ %TEMP%\icarus-fuzz\corpus\server
```

A long session is the same command with a bigger budget, run on demand. A
crash lands as `crash-<sha1>` where `-artifact_prefix` puts it: fix what it
found, then add the input to the committed corpus, renamed after what it
caught, and merge in what the session discovered:

```
build\fuzz\fuzz\Release\IcarusProtocol.FuzzClientDecode.exe -merge=1 fuzz\corpus\client %TEMP%\icarus-fuzz\corpus\client
```

Commit the corpus with the fix. From then on every `check` replays the
input under ASan, so the crash cannot come back quietly. Structure-aware
fuzzing with libprotobuf-mutator stays out until its Windows support is
confirmed.

## Dependencies

Each file in `cmake/deps/` declares one dependency through
[CPM.cmake](https://github.com/cpm-cmake/CPM.cmake), pinned to a full commit
SHA (its tag in a comment) and checked by SHA-256:

- `abseil.cmake`: abseil 20250512.1, the version protobuf v36.2 pins. It is
  declared first, so protobuf builds against it instead of fetching its own.
- `protobuf.cmake`: protobuf v36.2, built from source with its tests,
  install rules, upb and zlib off. The same file pins the prebuilt protoc
  36.2 release binary for the host (win64 or linux-x86_64) by URL and
  SHA-256. Generated headers refuse to compile against any other runtime
  version, so a bump changes both in the same commit.
- `doctest.cmake`: doctest 2.5.3, for the tests only.

Sources download once per machine into the user-wide CPM source cache that
ReIcarus and the server share: `CPM_SOURCE_CACHE` if set (CMake variable or
environment), else `CPM` under `XDG_CACHE_HOME` if that is set, else
`%USERPROFILE%\.cache\CPM` on Windows and `~/.cache/CPM` elsewhere.

## Using it from another repo

Pin it through CPM to a commit and link `Icarus::Protocol`:

```cmake
CPMAddPackage(
	NAME IcarusProtocol
	GITHUB_REPOSITORY korsil/Icarus-Protocol
	GIT_TAG <full commit SHA>)

target_link_libraries(Client PRIVATE Icarus::Protocol)
```

- The repo is public, so a clone needs no credentials, the server's Docker
  build included.
- protobuf, abseil and this library build in the consumer's C++ standard,
  since abseil needs one standard per build: C++20 in ReIcarus, C++17 in the
  server.
- They also take the consumer's MSVC runtime: with a
  `CMAKE_MSVC_RUNTIME_LIBRARY` that names no DLL, `protobuf_MSVC_STATIC_RUNTIME`
  and `ABSL_MSVC_STATIC_RUNTIME` are on, and off otherwise. A mismatch fails
  the link on `RuntimeLibrary`.
- The tests and doctest are left out unless this repo is the top-level
  project.

To work on the protocol and a consumer together, point CPM at a local
checkout with `CPM_IcarusProtocol_SOURCE` in the consumer's gitignored
`CMakeUserPresets.json`:

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "my-ninja",
      "inherits": "ninja",
      "cacheVariables": {
        "CPM_IcarusProtocol_SOURCE": "D:/Git/0Icarus/Icarus-Protocol"
      }
    }
  ]
}
```

Run this repo's `check` and `check-msvc` workflows before pinning a protocol
change.

## Schema

- Edition 2024, with `features.field_presence = IMPLICIT` in every file: a
  zero costs no bytes, as in proto3. A field that must tell "absent" from 0
  sets `EXPLICIT`.
- Packages `icarus.protocol.client` and `icarus.protocol.server` hold the
  packets, so both directions can have a packet of the same name. In C++
  that's `icarus::protocol::client::Move`. The package `icarus.protocol` holds
  the value types both directions share: `Position` and `Parts`.
- The schema holds only the packets the playable slice uses: 13 client
  packets and 15 server packets.
- Each direction has one envelope, `ClientPacket` or `ServerPacket`, holding
  one `oneof`. A packet's field number in it is its packet id; "Packet ids"
  below says how to pick one.
- `Hello` (client, id 100) and `Disconnect` (server, id 100) are frozen: two
  different protocol versions must both understand them, so their ids and
  fields never change. New `Disconnect` reasons may be added; existing ones
  keep their numbers.
- The protocol version is a hash of the schema, so nobody bumps it by hand.
  protoc writes the schema's descriptor set with no imports and no source
  info, and the build takes the first 64 bits of its SHA-256. The generated
  `Version.h` holds it as `kProtocolVersion`, and its first 8 hex digits as
  `kProtocolVersionShort` for logs and the login screen. A schema edit
  regenerates both on the next build. `Hello` carries the version, and the
  client's and the server's must match exactly.
- Names, numbers, types and options change the version, our own options as
  well as protobuf's, such as `features.field_presence`. So does adding,
  removing or reordering messages, fields or enum values, and adding a schema
  file.
- Comments and formatting leave the version as it is. The descriptor set holds
  no comments, and whitespace, line breaks and line endings never reach it.
- A protobuf pin bump may change the version with no schema change, if the
  new protoc writes the descriptor set differently. That's harmless, because
  client and server both pin the same Icarus-Protocol commit and so hash with
  the same protoc.
- Field rules:
  - positions are integer centimetres from the base of the game map the
    connection is on;
  - yaw is a `float` in degrees, [0, 360);
  - a time field names its unit (`_ms`, `_s`, `_min`), and core times are
    `uint64` milliseconds;
  - ids, VIDs, counts and amounts are `uint32` or `uint64`, a value that can
    go negative is `sint32` or `sint64`, and the login key is `fixed64`. Plain
    `int32` and `int64` take 10 bytes for a negative value, so no field uses
    them, nor `double`;
  - text is `string` (UTF-8), and every enum's 0 is `*_UNSPECIFIED`;
  - client packets carry no timestamps.
- `Credentials.password` is marked `debug_redact`, so `ToText` never prints
  it.

## Bounds

`Decode` makes every decision about malformed input, so no handler runs on a
client packet that breaks a rule of the schema. `options.proto` declares
`Bounds`, an option for the fields of client packets and of the messages
inside them:

- `max_bytes` for `string` and `bytes`. A string's limit counts UTF-8 bytes,
  not letters.
- `max_count` for `repeated`.
- `min`, `max` and `below` for numbers, where `below` leaves its value out.
  They are only for ranges that never change, such as an angle's. A limit that
  game rules or game data set, such as the highest level, stays with the
  handlers.

```proto
string login = 1 [(icarus.protocol.bounds).max_bytes = 30];
float yaw = 2 [(icarus.protocol.bounds) = { min: 0 below: 360 }];
```

| Field | Bound | From |
|---|---|---|
| `Credentials.login` | 30 bytes | the server's `LOGIN_MAX_LEN` |
| `Credentials.password` | 16 bytes | the server's `PASSWD_MAX_LEN` |
| `GmCommand.text` | 128 bytes | the command word buffer in the server's `interpret_command` |
| `yaw` in `Move`, `Stop` and `Attack` | [0, 360) | degrees |
| `Attack.step` | at most 7 | the server's eight combo attack motions, counted from 0 |

`Decode` also refuses three things in every client packet with no option: a
float that isn't finite, an enum value that is 0 or that the schema doesn't
know, and a string that holds a C0 control byte (0x00 to 0x1F) or DEL (0x7F).
Enums are open in edition 2024, so a parsed packet keeps a value it doesn't
know.

No client string needs a control byte. The server copies strings with C
string calls, so a NUL would cut `Credentials.login` short after `Decode`
passed it. Tab and the line breaks are refused too, since no client string is
text of more than one line. The legacy client never typed one: its edit lines
take Enter as send and Tab as a focus key (`CIME::WMChar` in
`EterLib/IME.cpp`, `CPythonIME::OnWM_CHAR` in `UserInterface/PythonIME.cpp`),
and only a paste could carry one in. The server's `interpret_command` splits a
GM command's words at any white space (`first_cmd` in `game/src/utils.cpp`),
so a space does what a tab would.

The first time it runs, `Decode` reads the options into one rule table per
message type under `ClientPacket`, then walks the table for each client packet
it parses. A type with nothing to check has an empty table. A broken rule gives
`Malformed`, with reason `ControlByte` for a control byte and `OutOfBounds` for
the rest, and the field's full name in `DecodeResult::field`, such as
`icarus.protocol.client.Credentials.login`.

Rules that depend on game state, such as a position inside the current game map
or a VID that exists, stay with the handlers. They answer as the game does
(snap back, ignore) and never close the connection. Server packets have no
bounds but the cap.

The tests fail when a client `string`, `bytes` or `repeated` field declares no
maximum, and when a bound sits on a field it can't limit, such as `max_bytes`
on a number. Bounds are part of the descriptor set, so adding or changing one
changes the protocol version.

## Packet ids

A packet's id is its field number in `ClientPacket` or `ServerPacket`. On the
wire it is the packet's tag: a varint of `(id << 3) | 2`, with 7 bits of
payload per byte ([encoding][encoding]). Ids 1-15 take one byte, 16-2047 two,
and 2048-262143 three. Protobuf allows field numbers up to 536,870,911, except
19,000-19,999 ([assigning field numbers][assigning]); these ids stay below 2048.

To add a packet:

1. If a connection sends or gets it about once a second or more in a busy
   game map, it may take a free id in 1-15. Today those are movement, combat
   and characters coming into and leaving view: client `Move`, `Stop`,
   `Attack` and `Hit`; server `Move`, `Stop`, `Attack`, `Spawn`, `Remove`,
   `Damage`, `Health` and `Die`.
2. Otherwise it takes the next free id in its domain's block. The block table
   is at the top of `proto/icarus/protocol/common.proto`. A block holds 50 ids,
   and both directions share the table, so a domain has the same block in each
   envelope: `Ping` and `Pong` are both 103 in the session block.
3. A new domain takes the lowest free block. So does a domain that has filled
   its block, and the table lists the new block next to its first one.

Why these numbers:

- **One-byte ids are scarce.** Each direction has 15, and an id is never
  reused, so a packet that leaves 1-15 takes its id with it. Protobuf gives
  1-15 to "the most-frequently-set fields" ([assigning field
  numbers][assigning]). Here the byte is paid on every packet: a server `Move`
  carries it for each leg of every character in view, while `Ping` goes out
  once every 5 s. The rate rule leaves 11 client ids and 7 server ids free for
  packets a later feature sends that often, such as items dropping in view or
  skill effects.
- **Blocks of 50, not 100.** From 100 to 1999 there is room for 38 blocks of
  50 but only 19 of 100. The legacy server's `packet.h` has 75 client and 110
  server headers, plus subheaders, which group into about 30 domains: items,
  shops, trade, chat, party, guild, quests, skills and more. Its largest, the
  guild, has 21 server subheaders and 15 client ones, so 50 ids hold a domain.
- **A full block continues elsewhere.** Steam numbers its messages in blocks
  per subsystem from round numbers (`BaseGeneral` 100, `BaseGM` 300,
  `BaseClient` 700), and its client messages ran out twice and went on at
  `BaseClient2` 5400 and `BaseClient3` 9800 ([emsg.steamd][steam]). Here
  the table lists every block a domain has.
- **Blocks start at 100,** where `Hello` and `Disconnect` were frozen first,
  so 16-99 stays unused. Past 2047 a tag takes three bytes, so the blocks end
  there. If they ever run out, rare packets can go above 2047 for one more byte
  each.
- **Blocks keep parallel work apart.** Two tickets that add packets to
  different domains take ids from different blocks, so their merges can't
  collide on a number, and an id in a log names its domain.
- **One envelope holds any number of packets.** Protobuf warns against
  messages with hundreds of fields, since in C++ each costs about 65 bits
  whether it is set or not ([dos and don'ts][lots]). The envelopes don't pay
  that: the fields of a oneof share memory ([oneof][oneof]).

Retiring an id:

- An id that has been merged is never used again. "Reusing a field number
  makes decoding wire-format messages ambiguous" ([assigning field
  numbers][assigning]), and protobuf's best practices say the same ([dos and
  don'ts][reuse]). Until an id is merged, it can still change.
- A retired packet's field goes out of the envelope, and its id and field
  name go into `reserved` there, in two statements, since one statement can't
  mix numbers and names: `reserved 104;` and `reserved retired_packet;`.
  Edition 2024 writes reserved names as identifiers, without quotes. Protobuf
  asks for the name too, for text format ([deleting fields][deleting]): no
  later packet can take the name, so an old `ToText` trace still means what it
  said.
- The same goes for a field inside a packet and for an enum value ([dos and
  don'ts][reserve]). Inside a packet, fields 1-15 also take a one-byte tag, so
  they go to the fields set most often.

[encoding]: https://protobuf.dev/programming-guides/encoding/#structure
[assigning]: https://protobuf.dev/programming-guides/editions/#assigning
[deleting]: https://protobuf.dev/programming-guides/editions/#deleting
[oneof]: https://protobuf.dev/programming-guides/editions/#oneof
[reuse]: https://protobuf.dev/best-practices/dos-donts/#reuse-number
[reserve]: https://protobuf.dev/best-practices/dos-donts/#reserve-tag-numbers
[lots]: https://protobuf.dev/best-practices/dos-donts/#lots-of-fields
[steam]: https://github.com/SteamRE/SteamKit/blob/master/Resources/SteamLanguage/emsg.steamd

## Phases

A connection's phase decides which client packets a core accepts. The auth
core has hello and auth; a channel core has hello, login, select, world entry
and world. The packet that moves a connection to the next phase is the
transition, and no packet announces a phase.

`options.proto` declares the `Phase` enum and two options for the fields of
`ClientPacket`, each given once per phase:

- `accepted_in`: the phases that accept the packet. A core closes the
  connection with `Disconnect{phase violation}` on a packet its phase doesn't
  accept.
- `dropped_in`: the phases that drop the packet without closing, because it
  can still be in flight from the phase before. None does yet; warp will need
  it.

```proto
Ping ping = 103 [
  (accepted_in) = PHASE_AUTH,
  (accepted_in) = PHASE_LOGIN,
  ...
];
```

| Phase | Accepts |
|---|---|
| hello | `Hello` |
| auth | `Credentials`, `Ping` |
| login | `Login`, `Ping` |
| select | `CharacterSelect`, `Ping` |
| world entry | `WorldReady`, `Ping` |
| world | `Move`, `Stop`, `Attack`, `Hit`, `Target`, `Restart`, `GmCommand`, `Ping` |

The table lives in the schema, so the protocol version covers it, and
`Accepts` (see Codec) answers from it on both sides. The server will gate
every client packet with it, a client's debug build will assert that it never
sends a packet out of phase, and the Bot will pick wrong-phase packets from
it. The tests hold the table above and fail when the schema disagrees with it.
They also require every client packet to be accepted in some phase, `Hello`
only in hello, and `Ping` in every phase after hello.

## Codec

`icarus/protocol/Codec.h`, namespace `icarus::protocol`. It keeps no state and
does no socket I/O. On the wire a packet is a varint length, then the
envelope. The length can't exceed the cap: 4 KiB for a client packet, 64 KiB
for a server packet.

- `Decode(data, size, packet)` decodes the packet at the start of `data` into
  `packet`, which may live on an `Arena`. It returns `Complete` with the bytes
  the packet took, `NeedMore` with the whole packet's size once the length is
  read (0 before), or `Malformed` with a reason: an over-cap length (refused
  after at most 2 bytes for a client packet and 3 for a server packet, before
  the body is buffered), a length with a redundant byte, an envelope that
  doesn't parse, holds no packet or holds an unknown packet id, or a client
  packet field out of its bounds or a client string with a control byte (see
  Bounds). A string that isn't valid UTF-8 doesn't parse: both schema files
  keep edition 2024's `utf8_validation` default, `VERIFY`, and protobuf logs
  one error line naming the field.
- `Encode(packet, out)` appends the length and the envelope. An over-cap
  packet appends nothing, is logged through abseil, and returns false. So does
  a packet with a string that isn't valid UTF-8, in either direction:
  serializing would only log it and send it, so `Encode` checks each string
  first with protobuf's own check, the one its parser runs. It skips packet
  types that have no string.
- `AppendLengthPrefix(out, length)` appends a length with no check, for tests
  and the Bot that need lengths which disagree with the body.
- `Accepts(phase, id)` says whether a connection in `phase` accepts the
  client packet with packet id `id`, from the `accepted_in` options (see
  Phases). It reads them into a table on its first call. No phase accepts no
  packet or an unknown id, and the unspecified phase or one the schema doesn't
  declare accepts nothing. `Decode` never asks it: a core decodes a packet,
  gates it with `Accepts`, then dispatches it.
- `PacketName(id)` returns a packet's name, such as `Move`, for either
  envelope's `PacketCase`. No packet and an unknown id give an empty name.
- `ToText(message)` prints an envelope or a packet on one line of protobuf
  text format for packet traces, such as
  `move { destination { x: 1250 y: 800 } yaw: 90.5 }`. Strings print quoted
  and escaped, and a field marked `debug_redact` prints as `[REDACTED]`. It is
  built on `TextFormat::Printer`; `DebugString` isn't used, since protobuf v30
  starts it with a marker that changes per process.
