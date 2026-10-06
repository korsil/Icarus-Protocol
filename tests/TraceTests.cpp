#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <string_view>

namespace
{

	using icarus::protocol::PacketName;
	using icarus::protocol::ToText;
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

	template <typename Envelope> void CheckEveryPacketPrintsOnOneLine()
	{
		for (const auto *packet : Packets::PacketsOf<Envelope>())
		{
			CAPTURE(packet->name());
			const std::string text = ToText(Packets::Filled<Envelope>(packet));
			CAPTURE(text);
			CHECK_FALSE(text.empty());
			CHECK(text.find_first_of("\r\n") == std::string::npos);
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

	TEST_CASE("ToText prints a packet's fields on one line")
	{
		ClientPacket move;
		move.mutable_move()->mutable_destination()->set_x(1250);
		move.mutable_move()->mutable_destination()->set_y(800);
		move.mutable_move()->set_yaw(90.5f);
		CHECK(ToText(move) ==
		      "move { destination { x: 1250 y: 800 } yaw: 90.5 }");
		CHECK(ToText(move.move()) ==
		      "destination { x: 1250 y: 800 } yaw: 90.5");

		ServerPacket disconnect;
		disconnect.mutable_disconnect()->set_detail("two\nlines");
		CHECK(ToText(disconnect) == R"(disconnect { detail: "two\nlines" })");
	}

	TEST_CASE("The ToText of Credentials never holds the password")
	{
		ClientPacket packet;
		packet.mutable_credentials()->set_login("tester");
		packet.mutable_credentials()->set_password("hunter2");

		CHECK(ToText(packet) ==
		      R"(credentials { login: "tester" password: [REDACTED] })");
		CHECK(ToText(packet.credentials()) ==
		      R"(login: "tester" password: [REDACTED])");
	}

	TEST_CASE("Every packet prints on one line")
	{
		// Every string in the filled packets holds a line break.
		CheckEveryPacketPrintsOnOneLine<ClientPacket>();
		CheckEveryPacketPrintsOnOneLine<ServerPacket>();
	}
}
