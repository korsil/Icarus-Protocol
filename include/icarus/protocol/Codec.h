#pragma once

#include <icarus/protocol/Version.h>
#include <icarus/protocol/client.pb.h>
#include <icarus/protocol/options.pb.h>
#include <icarus/protocol/server.pb.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Turns packets into bytes and back. On the wire each packet is a varint
// length, then one envelope (ClientPacket or ServerPacket) of that many
// bytes. The codec keeps no state and does no socket I/O: callers read and
// write the bytes.
namespace icarus::protocol
{

	// The most bytes an envelope may have, length prefix not counted.
	inline constexpr std::size_t kClientPacketCap = 4 * 1024;
	inline constexpr std::size_t kServerPacketCap = 64 * 1024;

	enum class DecodeStatus
	{
		Complete,
		NeedMore,
		Malformed
	};

	enum class MalformedReason
	{
		None,
		// The length is over the direction's cap.
		OverCap,
		// The length's varint is longer than it needs to be.
		BadLength,
		// The envelope doesn't parse, or a string in it isn't valid UTF-8.
		ParseFailure,
		// The envelope holds no packet.
		NoPacket,
		// The envelope holds a packet id this schema doesn't know.
		UnknownId,
		// A field of a client packet is past its bounds (options.proto): over
		// its maximum or under its minimum, a float that isn't finite, or an
		// enum value that is 0 or that the schema doesn't know.
		OutOfBounds,
		// A string of a client packet holds a C0 control byte (0x00 to 0x1F,
		// tab and line breaks among them) or DEL (0x7F). The server copies
		// strings with C string calls, which a NUL cuts short, and no client
		// string is text of more than one line.
		ControlByte
	};

	struct DecodeResult
	{
		DecodeStatus status;
		// Complete: the bytes the packet took, length prefix included.
		// NeedMore: the whole packet's size once the length is read, else 0.
		std::size_t size;
		MalformedReason reason;
		// OutOfBounds and ControlByte: the field's full name, such as
		// "icarus.protocol.client.Credentials.login". Empty otherwise.
		std::string_view field = {};
	};

	// Decodes the packet at the start of `data` into `out`, which may live on
	// an Arena. Over-cap lengths are refused as soon as the length is read:
	// after at most 2 bytes for a client packet and 3 for a server packet. A
	// client packet must also keep its fields' bounds, and its strings must
	// hold no control byte.
	DecodeResult Decode(const std::uint8_t *data, std::size_t size,
	                    client::ClientPacket &out);
	DecodeResult Decode(const std::uint8_t *data, std::size_t size,
	                    server::ServerPacket &out);

	// Appends the packet's length and envelope to `out`. An over-cap packet,
	// or one with a string that isn't valid UTF-8, appends nothing, is logged,
	// and returns false.
	bool Encode(const client::ClientPacket &packet, std::string &out);
	bool Encode(const server::ServerPacket &packet, std::string &out);

	// Appends `length` as a varint, with no check against the caps.
	void AppendLengthPrefix(std::string &out, std::uint64_t length);

	// Whether a connection in `phase` accepts the client packet with packet id
	// `id`, by the accepted_in options in the schema. False for no packet, an
	// id the schema doesn't know and the unspecified phase. Decode never asks:
	// a core gates each decoded packet with this before it dispatches.
	bool Accepts(Phase phase, client::ClientPacket::PacketCase id);

	// The name of the packet with packet id `id`, such as "Move", for logs and
	// packet traces. Empty for no packet and for an id the schema doesn't
	// know.
	std::string_view PacketName(client::ClientPacket::PacketCase id);
	std::string_view PacketName(server::ServerPacket::PacketCase id);

	// The fields of `message`, an envelope or a packet, as one line of protobuf
	// text format for packet traces: `move { destination { x: 1 y: 2 } }`.
	// Strings print quoted, with line breaks and non-ASCII bytes escaped. A
	// packet field marked debug_redact, such as the password, prints as
	// [REDACTED].
	std::string ToText(const google::protobuf::Message &message);

} // namespace icarus::protocol
