#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>

#include <set>
#include <string>

namespace
{

	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	template <typename Envelope> std::set<std::string> PacketNames()
	{
		std::set<std::string> names;
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			names.emplace(packet->message_type()->name());
		}
		return names;
	}

	// Packets with ids 1-15, whose tag takes one byte: the ones the world
	// sends most often.
	template <typename Envelope>
	void CheckOneByteIds(const std::set<std::string> &frequent)
	{
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			const std::string name(packet->message_type()->name());
			CAPTURE(name);
			if (frequent.count(name) != 0)
			{
				CHECK(packet->number() >= 1);
				CHECK(packet->number() <= 15);
			}
			else
			{
				CHECK(packet->number() >= 100);
				CHECK(packet->number() <= 2047);
			}
		}
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("Each direction holds the slice's packets and no others")
	{
		CHECK(PacketNames<ClientPacket>() ==
		      std::set<std::string>{ "Hello", "Credentials", "Login",
		                             "CharacterSelect", "WorldReady", "Ping",
		                             "Move", "Stop", "Attack", "Hit", "Target",
		                             "Restart", "GmCommand" });
		CHECK(PacketNames<ServerPacket>() ==
		      std::set<std::string>{
		          "Welcome", "Disconnect", "AuthOk", "CharacterList",
		          "EnterWorld", "Pong", "Spawn", "Remove", "Update", "Move",
		          "Stop", "Attack", "Damage", "Health", "Die" });
	}

	TEST_CASE("Only the most frequent packets have one-byte packet ids")
	{
		CheckOneByteIds<ClientPacket>(
		    { "Move", "Stop", "Attack", "Hit", "Target", "Ping" });
		CheckOneByteIds<ServerPacket>({ "Move", "Stop", "Attack", "Spawn",
		                                "Remove", "Damage", "Health", "Die",
		                                "Update", "Pong" });
	}
}
