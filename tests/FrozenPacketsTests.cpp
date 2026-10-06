#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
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

	TEST_CASE("Disconnect's reasons keep their numbers")
	{
		// A client shows its own text for each reason by number, and a client
		// of another protocol version gets some of them too: a deadline before
		// its Hello arrives, malformed input in place of it. New reasons may
		// be added after these.
		const std::vector<std::pair<std::string_view, int>> frozen{
			{ "REASON_UNSPECIFIED", 0 },
			{ "REASON_VERSION_MISMATCH", 1 },
			{ "REASON_BAD_CREDENTIALS", 2 },
			{ "REASON_ACCOUNT_BLOCKED", 3 },
			{ "REASON_SERVER_FULL", 4 },
			{ "REASON_SHUTDOWN", 5 },
			{ "REASON_ALREADY_ONLINE", 6 },
			{ "REASON_BAD_LOGIN_KEY", 7 },
			{ "REASON_LOAD_FAILED", 8 },
			{ "REASON_MALFORMED_INPUT", 9 },
			{ "REASON_PHASE_VIOLATION", 10 },
			{ "REASON_DEADLINE", 11 },
			{ "REASON_KEEPALIVE_TIMEOUT", 12 },
			{ "REASON_KICKED", 13 },
			{ "REASON_DEAD_TOO_LONG", 14 }
		};

		for (const auto &reason : frozen)
		{
			CAPTURE(reason.first);
			const auto *value =
			    Disconnect::Reason_descriptor()->FindValueByName(reason.first);
			REQUIRE(value != nullptr);
			CHECK(value->number() == reason.second);
		}
	}
}
