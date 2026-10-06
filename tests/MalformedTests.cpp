#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

namespace
{

	using icarus::protocol::DecodeResult;
	using icarus::protocol::DecodeStatus;
	using icarus::protocol::MalformedReason;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	template <typename Envelope>
	DecodeResult DecodeAs(const std::vector<std::uint8_t> &bytes)
	{
		Envelope decoded;
		return icarus::protocol::Decode(bytes.data(), bytes.size(), decoded);
	}

	bool IsMalformed(const DecodeResult &result, MalformedReason reason)
	{
		return result.status == DecodeStatus::Malformed &&
		       result.reason == reason;
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("An envelope with no packet is malformed")
	{
		const std::vector<std::uint8_t> empty{ 0x00 };
		CHECK(IsMalformed(DecodeAs<ClientPacket>(empty),
		                  MalformedReason::NoPacket));
		CHECK(IsMalformed(DecodeAs<ServerPacket>(empty),
		                  MalformedReason::NoPacket));
	}

	TEST_CASE("An envelope with an unknown packet id is malformed")
	{
		// Packet id 99 is in neither direction's schema.
		const std::vector<std::uint8_t> unknown{ 0x03, // length
			                                     0x98,
			                                     0x06, // packet id 99, varint
			                                     0x01 };
		CHECK(IsMalformed(DecodeAs<ClientPacket>(unknown),
		                  MalformedReason::UnknownId));
		CHECK(IsMalformed(DecodeAs<ServerPacket>(unknown),
		                  MalformedReason::UnknownId));

		const std::vector<std::uint8_t> nextToAKnownOne{
			0x06,             // length
			0xa2, 0x06, 0x00, // packet id 100, empty
			0x98, 0x06, 0x01  // packet id 99
		};
		CHECK(IsMalformed(DecodeAs<ClientPacket>(nextToAKnownOne),
		                  MalformedReason::UnknownId));
		CHECK(IsMalformed(DecodeAs<ServerPacket>(nextToAKnownOne),
		                  MalformedReason::UnknownId));
	}

	TEST_CASE("An envelope that doesn't parse is malformed")
	{
		const std::vector<std::uint8_t> badWireType{ 0x01, 0x0f };
		CHECK(IsMalformed(DecodeAs<ClientPacket>(badWireType),
		                  MalformedReason::ParseFailure));
		CHECK(IsMalformed(DecodeAs<ServerPacket>(badWireType),
		                  MalformedReason::ParseFailure));

		const std::vector<std::uint8_t> packetPastTheEnvelope{
			0x04,       // length
			0xa2, 0x06, // packet id 100
			0x05,       // 5 bytes, of which 1 follows
			0x08
		};
		CHECK(IsMalformed(DecodeAs<ClientPacket>(packetPastTheEnvelope),
		                  MalformedReason::ParseFailure));
		CHECK(IsMalformed(DecodeAs<ServerPacket>(packetPastTheEnvelope),
		                  MalformedReason::ParseFailure));
	}

	TEST_CASE("A length longer than its varint needs is malformed")
	{
		// 0 and 1 in two bytes: a valid varint, but one no encoder writes.
		const std::vector<std::uint8_t> zero{ 0x80, 0x00 };
		CHECK(IsMalformed(DecodeAs<ClientPacket>(zero),
		                  MalformedReason::BadLength));
		const std::vector<std::uint8_t> one{ 0x81, 0x80, 0x00 };
		CHECK(IsMalformed(DecodeAs<ServerPacket>(one),
		                  MalformedReason::BadLength));
	}
}
