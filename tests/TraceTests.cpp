#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <set>
#include <string_view>

namespace
{

	using icarus::protocol::PacketName;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	template <typename Envelope> void CheckEveryPacketHasAName()
	{
		std::set<std::string_view> names;
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			CAPTURE(packet->name());
			const std::string_view name = PacketName(
			    static_cast<typename Envelope::PacketCase>(packet->number()));
			CHECK_FALSE(name.empty());
			CHECK(names.insert(name).second);
		}
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("Every packet has a name of its own")
	{
		CheckEveryPacketHasAName<ClientPacket>();
		CheckEveryPacketHasAName<ServerPacket>();

		CHECK(PacketName(ClientPacket::kMove) == "Move");
		CHECK(PacketName(ClientPacket::kCredentials) == "Credentials");
		CHECK(PacketName(ServerPacket::kCharacterList) == "CharacterList");
		CHECK(PacketName(ServerPacket::kDisconnect) == "Disconnect");
	}

	TEST_CASE("No packet, and an id the schema doesn't know, have no name")
	{
		CHECK(PacketName(ClientPacket::PACKET_NOT_SET).empty());
		CHECK(PacketName(ServerPacket::PACKET_NOT_SET).empty());
		// Packet id 99 is in neither direction's schema.
		CHECK(PacketName(static_cast<ClientPacket::PacketCase>(99)).empty());
		CHECK(PacketName(static_cast<ServerPacket::PacketCase>(99)).empty());
	}
}
