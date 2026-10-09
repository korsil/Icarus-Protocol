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
| `proto/icarus/protocol/` | The schema: `client.proto` (client packets), `server.proto` (server packets) |
| `include/icarus/protocol/Codec.h` | The codec |
| `src/` | The codec's code |
| `tests/` | doctest tests, built only when this repo is the top-level project |
| `cmake/deps/` | One file per dependency, each pinned to a commit |
| `CMakePresets.json` | The presets and the `check` workflow |

protoc generates the C++ code at build time into `<build>/generated/`, so
generated files are never committed. Include them as
`<icarus/protocol/client.pb.h>` and `<icarus/protocol/server.pb.h>`. The
build also writes `<icarus/protocol/Version.h>` there (see Schema). `Codec.h`
includes all three.

## Build

The presets use clang-cl from Visual Studio 2026, so run them from a VS 2026
developer shell (x64), where `VCINSTALLDIR` is set.

| Preset | What |
|---|---|
| `ninja` (configure, build, test) | Ninja Multi-Config in `build/ninja`, with the configurations Debug, Release and Asan. The build and test presets use Debug |
| `asan` (build, test) | The Asan configuration of the `ninja` tree: Release with AddressSanitizer on every target, protobuf and abseil included |
| `vs2026` (configure, build) | A Visual Studio 2026 solution in `build/vs2026`, ClangCL toolset, Debug and Release |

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
fields in classes that aren't standard-layout. Dependencies keep their own
flags.

## The `check` workflow

```
cmake --workflow --preset check
```

It is this repo's gate, since no remote CI runs. It configures the `ninja` tree,
builds and tests Debug, then builds and tests Asan. A CMake workflow uses a
single configure preset for all its steps, which is why the ASan build is a
configuration of the `ninja` tree rather than a tree of its own. It needs
nothing but a VS 2026 developer shell and network access for the first
download.

Each doctest test case is one CTest test, labelled with its doctest test
suite. Every case belongs to the suite `unit`, and the build fails on a case
outside it.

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

- The repo is private; git fetches it through the credential manager that
  `git push` already uses.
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

Run this repo's `check` workflow before pinning a protocol change.

## Schema

- Edition 2024, with `features.field_presence = IMPLICIT` in every file: a
  zero costs no bytes, as in proto3. A field that must tell "absent" from 0
  sets `EXPLICIT`.
- Packages `icarus.protocol.client` and `icarus.protocol.server`, so both
  directions can have a packet of the same name. In C++ that's
  `icarus::protocol::client::Hello`.
- Each direction has one envelope, `ClientPacket` or `ServerPacket`, holding
  one `oneof`. A packet's field number in it is its packet id: 1-15 (one-byte
  tags) for the most frequent packets, then blocks of 100 from 100 upward
  (100-199 session, 200-299 characters, ...), all within 2047. Ids are never
  reused.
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
  doesn't parse, holds no packet, or holds an unknown packet id.
- `Encode(packet, out)` appends the length and the envelope. An over-cap
  packet appends nothing, is logged through abseil, and returns false.
- `AppendLengthPrefix(out, length)` appends a length with no check, for tests
  and the Bot that need lengths which disagree with the body.
