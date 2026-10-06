#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/util/message_differencer.h>

#include <cstdint>
#include <string>
#include <vector>

namespace
{

	using icarus::protocol::DecodeStatus;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	template <typename Envelope> void CheckEveryPacketRoundTrips()
	{
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			CAPTURE(packet->name());
			const Envelope sent = Packets::Filled<Envelope>(packet);
			const std::vector<std::uint8_t> bytes = Packets::Encoded(sent);

			Envelope received;
			const auto result =
			    icarus::protocol::Decode(bytes.data(), bytes.size(), received);
			REQUIRE(result.status == DecodeStatus::Complete);
			CHECK(result.size == bytes.size());

			std::string differences;
			google::protobuf::util::MessageDifferencer differencer;
			differencer.ReportDifferencesToString(&differences);
			CHECK_MESSAGE(differencer.Compare(sent, received), differences);
		}
	}

} // namespace

TEST_SUITE("unit")
{
	// Covers a packet added to the schema with no edit here.
	TEST_CASE("Every packet comes back unchanged through Encode and Decode")
	{
		CheckEveryPacketRoundTrips<ClientPacket>();
		CheckEveryPacketRoundTrips<ServerPacket>();
	}
}
