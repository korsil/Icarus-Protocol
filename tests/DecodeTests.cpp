#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/arena.h>

#include <array>
#include <cstdint>
#include <vector>

namespace
{

	using icarus::protocol::Decode;
	using icarus::protocol::DecodeStatus;
	using icarus::protocol::MalformedReason;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::Disconnect;
	using icarus::protocol::server::ServerPacket;

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("A client packet as big as the 4 KiB cap decodes")
	{
		ClientPacket packet;
		packet.mutable_hello()->set_protocol_version(7);
		Packets::PadTo(packet, *packet.mutable_hello(), 4096);
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);

		ClientPacket decoded;
		const auto result = Decode(bytes.data(), bytes.size(), decoded);
		CHECK(result.status == DecodeStatus::Complete);
		CHECK(result.size == bytes.size());
		CHECK(decoded.hello().protocol_version() == 7);
	}

	TEST_CASE("A client length over the cap is malformed from the length alone")
	{
		ClientPacket decoded;
		SUBCASE("4097")
		{
			const std::vector<std::uint8_t> length{ 0x81, 0x20 };
			const auto result = Decode(length.data(), length.size(), decoded);
			CHECK(result.status == DecodeStatus::Malformed);
			CHECK(result.reason == MalformedReason::OverCap);
		}
		SUBCASE("A varint that goes on past 2 bytes")
		{
			const std::vector<std::uint8_t> length{ 0x80, 0x80 };
			const auto result = Decode(length.data(), length.size(), decoded);
			CHECK(result.status == DecodeStatus::Malformed);
			CHECK(result.reason == MalformedReason::OverCap);
		}
	}

	TEST_CASE("A server packet as big as the 64 KiB cap decodes")
	{
		ServerPacket packet;
		packet.mutable_disconnect()->set_detail("d");
		Packets::PadTo(packet, *packet.mutable_disconnect(), 65536);
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);

		ServerPacket decoded;
		const auto result = Decode(bytes.data(), bytes.size(), decoded);
		CHECK(result.status == DecodeStatus::Complete);
		CHECK(result.size == bytes.size());
		CHECK(decoded.disconnect().detail() == "d");
	}

	TEST_CASE("A server length over the cap is malformed from the length alone")
	{
		ServerPacket decoded;
		SUBCASE("65537")
		{
			const std::vector<std::uint8_t> length{ 0x81, 0x80, 0x04 };
			const auto result = Decode(length.data(), length.size(), decoded);
			CHECK(result.status == DecodeStatus::Malformed);
			CHECK(result.reason == MalformedReason::OverCap);
		}
		SUBCASE("A varint that goes on past 3 bytes")
		{
			const std::vector<std::uint8_t> length{ 0x80, 0x80, 0x80 };
			const auto result = Decode(length.data(), length.size(), decoded);
			CHECK(result.status == DecodeStatus::Malformed);
			CHECK(result.reason == MalformedReason::OverCap);
		}
	}

	TEST_CASE("A truncated length needs more bytes, with no size yet")
	{
		ClientPacket client;
		const std::vector<std::uint8_t> empty;
		const auto nothing = Decode(empty.data(), empty.size(), client);
		CHECK(nothing.status == DecodeStatus::NeedMore);
		CHECK(nothing.size == 0);

		const std::vector<std::uint8_t> half{ 0x80 };
		const auto clientHalf = Decode(half.data(), half.size(), client);
		CHECK(clientHalf.status == DecodeStatus::NeedMore);
		CHECK(clientHalf.size == 0);

		ServerPacket server;
		const std::vector<std::uint8_t> twoThirds{ 0x80, 0x80 };
		const auto serverTwoThirds =
		    Decode(twoThirds.data(), twoThirds.size(), server);
		CHECK(serverTwoThirds.status == DecodeStatus::NeedMore);
		CHECK(serverTwoThirds.size == 0);
	}

	TEST_CASE("A packet cut short needs more bytes, up to its whole size")
	{
		ServerPacket packet;
		packet.mutable_disconnect()->set_detail("a detail");
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);

		for (std::size_t size = 1; size < bytes.size(); ++size)
		{
			CAPTURE(size);
			ServerPacket decoded;
			const auto result = Decode(bytes.data(), size, decoded);
			CHECK(result.status == DecodeStatus::NeedMore);
			CHECK(result.size == bytes.size());
		}
	}

	TEST_CASE("A packet decodes onto an arena")
	{
		ServerPacket packet;
		packet.mutable_disconnect()->set_reason(Disconnect::REASON_KICKED);
		packet.mutable_disconnect()->set_detail("by a GM");
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);

		// How the cores decode: an arena on a reused block, dropped once the
		// packet is handled.
		alignas(8) std::array<char, 8192> block;
		google::protobuf::Arena arena(block.data(), block.size());
		auto *decoded = google::protobuf::Arena::Create<ServerPacket>(&arena);
		const auto result = Decode(bytes.data(), bytes.size(), *decoded);

		REQUIRE(result.status == DecodeStatus::Complete);
		CHECK(decoded->GetArena() == &arena);
		CHECK(decoded->disconnect().GetArena() == &arena);
		CHECK(decoded->disconnect().reason() == Disconnect::REASON_KICKED);
		CHECK(decoded->disconnect().detail() == "by a GM");
	}
}
