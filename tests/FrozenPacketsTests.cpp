#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace
{

	using icarus::protocol::client::ClientPacket;

	std::vector<std::uint8_t> Bytes(const std::string &encoded)
	{
		return { encoded.begin(), encoded.end() };
	}

} // namespace

// Hello and Disconnect are the packets two different protocol versions both
// have to understand, so their bytes may never change. These goldens were
// written by hand from the protobuf wire format, not taken from the encoder.
TEST_SUITE("unit")
{
	TEST_CASE("Hello encodes to its frozen bytes")
	{
		ClientPacket packet;
		packet.mutable_hello()->set_protocol_version(0x0123456789abcdefULL);

		std::string encoded;
		REQUIRE(icarus::protocol::Encode(packet, encoded));

		const std::vector<std::uint8_t> expected{
			0x0c,       // length: 12 bytes
			0xa2, 0x06, // packet id 100, length-delimited
			0x09,       // Hello: 9 bytes
			0x09,       // field 1, fixed64
			0xef, 0xcd, 0xab, 0x89, 0x67, 0x45, 0x23, 0x01
		};
		CHECK(Bytes(encoded) == expected);
	}
}
