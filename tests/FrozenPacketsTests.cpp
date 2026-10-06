#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace
{

	using icarus::protocol::DecodeStatus;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::Disconnect;
	using icarus::protocol::server::ServerPacket;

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
	TEST_CASE("Hello encodes to its frozen bytes and decodes from them")
	{
		const std::vector<std::uint8_t> golden{
			0x0c,       // length: 12 bytes
			0xa2, 0x06, // packet id 100, length-delimited
			0x09,       // Hello: 9 bytes
			0x09,       // field 1, fixed64
			0xef, 0xcd, 0xab, 0x89, 0x67, 0x45, 0x23, 0x01
		};

		ClientPacket packet;
		packet.mutable_hello()->set_protocol_version(0x0123456789abcdefULL);
		std::string encoded;
		REQUIRE(icarus::protocol::Encode(packet, encoded));
		CHECK(Bytes(encoded) == golden);

		ClientPacket decoded;
		const auto result =
		    icarus::protocol::Decode(golden.data(), golden.size(), decoded);
		REQUIRE(result.status == DecodeStatus::Complete);
		CHECK(result.size == golden.size());
		REQUIRE(decoded.has_hello());
		CHECK(decoded.hello().protocol_version() == 0x0123456789abcdefULL);
	}

	TEST_CASE("Disconnect encodes to its frozen bytes and decodes from them")
	{
		const std::vector<std::uint8_t> golden{
			0x08,       // length: 8 bytes
			0xa2, 0x06, // packet id 100, length-delimited
			0x05,       // Disconnect: 5 bytes
			0x08, 0x01, // field 1, varint: reason 1, version mismatch
			0x12, 0x01, // field 2, length-delimited: 1 byte
			'v'         // detail
		};

		ServerPacket packet;
		packet.mutable_disconnect()->set_reason(
		    Disconnect::REASON_VERSION_MISMATCH);
		packet.mutable_disconnect()->set_detail("v");
		std::string encoded;
		REQUIRE(icarus::protocol::Encode(packet, encoded));
		CHECK(Bytes(encoded) == golden);

		ServerPacket decoded;
		const auto result =
		    icarus::protocol::Decode(golden.data(), golden.size(), decoded);
		REQUIRE(result.status == DecodeStatus::Complete);
		CHECK(result.size == golden.size());
		REQUIRE(decoded.has_disconnect());
		CHECK(decoded.disconnect().reason() ==
		      Disconnect::REASON_VERSION_MISMATCH);
		CHECK(decoded.disconnect().detail() == "v");
	}
}
