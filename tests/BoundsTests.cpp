#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace
{

	using icarus::protocol::DecodeResult;
	using icarus::protocol::DecodeStatus;
	using icarus::protocol::MalformedReason;
	using icarus::protocol::client::ClientPacket;

	DecodeResult Decoded(const ClientPacket &packet)
	{
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);
		ClientPacket decoded;
		return icarus::protocol::Decode(bytes.data(), bytes.size(), decoded);
	}

	// `within` decodes, and `past`, the same packet with `field` one step
	// past its bound, is out of bounds, naming `field`.
	void CheckBound(const ClientPacket &within, const ClientPacket &past,
	                std::string_view field)
	{
		CHECK(Decoded(within).status == DecodeStatus::Complete);
		const DecodeResult result = Decoded(past);
		CHECK(result.status == DecodeStatus::Malformed);
		CHECK(result.reason == MalformedReason::OutOfBounds);
		CHECK(result.size == 0);
		CHECK(result.field == field);
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("Each bound passes at its limit, and one past it is out of "
	          "bounds")
	{
		ClientPacket within;
		ClientPacket past;

		SUBCASE("A login of 30 bytes")
		{
			// Bounds count bytes: each "\xc3\xab" is one letter.
			within.mutable_credentials()->set_login(
			    "abcdefghijklmnopqrstuvwxyz\xc3\xab\xc3\xab");
			past.mutable_credentials()->set_login(
			    "abcdefghijklmnopqrstuvwxyz\xc3\xab\xc3\xab"
			    "a");
			CheckBound(within, past,
			           "icarus.protocol.client.Credentials.login");
		}
	}
}
