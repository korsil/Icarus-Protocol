#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>

#include <set>
#include <string>
#include <string_view>
#include <vector>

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

	// Packets with ids 1-15, whose tag takes one byte: the ones a connection
	// sends or gets about once a second or more in a busy game map. Every
	// other packet takes a two-byte id in its domain's block, from 100 up.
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

	std::vector<const google::protobuf::FieldDescriptor *> PacketFields()
	{
		auto fields = Packets::FieldsUnder(ClientPacket::descriptor());
		const auto server = Packets::FieldsUnder(ServerPacket::descriptor());
		fields.insert(fields.end(), server.begin(), server.end());
		return fields;
	}

	bool EndsWith(std::string_view text, std::string_view end)
	{
		return text.size() >= end.size() &&
		       text.substr(text.size() - end.size()) == end;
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
		CheckOneByteIds<ClientPacket>({ "Move", "Stop", "Attack", "Hit" });
		CheckOneByteIds<ServerPacket>({ "Move", "Stop", "Attack", "Spawn",
		                                "Remove", "Damage", "Health", "Die" });
	}

	TEST_CASE("No packet field is a plain int32, int64 or double")
	{
		// A negative int32 or int64 takes 10 bytes on the wire, where sint32
		// and sint64 take as few as the value needs. Floats are for what the
		// game model keeps as floats, and it keeps no doubles.
		for (const auto *field : PacketFields())
		{
			CAPTURE(field->full_name());
			CHECK(field->type() !=
			      google::protobuf::FieldDescriptor::TYPE_INT32);
			CHECK(field->type() !=
			      google::protobuf::FieldDescriptor::TYPE_INT64);
			CHECK(field->type() !=
			      google::protobuf::FieldDescriptor::TYPE_DOUBLE);
		}
	}

	TEST_CASE("Every enum in a packet has 0 as its unspecified value")
	{
		for (const auto *field : PacketFields())
		{
			const google::protobuf::EnumDescriptor *type = field->enum_type();
			if (type == nullptr)
			{
				continue;
			}
			CAPTURE(type->full_name());
			const google::protobuf::EnumValueDescriptor *zero =
			    type->FindValueByNumber(0);
			REQUIRE(zero != nullptr);
			CHECK(EndsWith(zero->name(), "_UNSPECIFIED"));
		}
	}
}
