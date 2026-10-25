#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace
{

	using icarus::protocol::DecodeResult;
	using icarus::protocol::DecodeStatus;
	using icarus::protocol::MalformedReason;
	using icarus::protocol::client::ClientPacket;
	using icarus::protocol::server::ServerPacket;

	DecodeResult Decoded(const ClientPacket &packet)
	{
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);
		ClientPacket decoded;
		return icarus::protocol::Decode(bytes.data(), bytes.size(), decoded);
	}

	void CheckMalformed(const ClientPacket &packet, MalformedReason reason,
	                    std::string_view field)
	{
		const DecodeResult result = Decoded(packet);
		CHECK(result.status == DecodeStatus::Malformed);
		CHECK(result.reason == reason);
		CHECK(result.size == 0);
		CHECK(result.field == field);
	}

	void CheckOutOfBounds(const ClientPacket &packet, std::string_view field)
	{
		CheckMalformed(packet, MalformedReason::OutOfBounds, field);
	}

	// `within` decodes, and `past`, the same packet with `field` one step
	// past its bound, is out of bounds, naming `field`.
	void CheckBound(const ClientPacket &within, const ClientPacket &past,
	                std::string_view field)
	{
		CHECK(Decoded(within).status == DecodeStatus::Complete);
		CheckOutOfBounds(past, field);
	}

	// Checks both ends of [0, 360) on the yaw of the packet `packetIn` puts
	// in an envelope.
	template <typename PacketIn>
	void CheckYaw(PacketIn packetIn, std::string_view field)
	{
		const auto withYaw = [&](float yaw)
		{
			ClientPacket envelope;
			packetIn(envelope)->set_yaw(yaw);
			return envelope;
		};
		CheckBound(withYaw(std::nextafter(360.0f, 0.0f)), withYaw(360.0f),
		           field);
		CheckBound(withYaw(0.0f),
		           withYaw(-std::numeric_limits<float>::denorm_min()), field);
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
		SUBCASE("A password of 16 bytes")
		{
			within.mutable_credentials()->set_password(std::string(16, 'p'));
			past.mutable_credentials()->set_password(std::string(17, 'p'));
			CheckBound(within, past,
			           "icarus.protocol.client.Credentials.password");
		}
		SUBCASE("A GM command of 128 bytes")
		{
			within.mutable_gm_command()->set_text(std::string(128, 'g'));
			past.mutable_gm_command()->set_text(std::string(129, 'g'));
			CheckBound(within, past, "icarus.protocol.client.GmCommand.text");
		}
		SUBCASE("Move's yaw in [0, 360)")
		{
			CheckYaw([](ClientPacket &packet) { return packet.mutable_move(); },
			         "icarus.protocol.client.Move.yaw");
		}
		SUBCASE("Stop's yaw in [0, 360)")
		{
			CheckYaw([](ClientPacket &packet) { return packet.mutable_stop(); },
			         "icarus.protocol.client.Stop.yaw");
		}
		SUBCASE("Attack's yaw in [0, 360)")
		{
			CheckYaw([](ClientPacket &packet)
			         { return packet.mutable_attack(); },
			         "icarus.protocol.client.Attack.yaw");
		}
		SUBCASE("A combo step of 7")
		{
			within.mutable_attack()->set_step(7);
			past.mutable_attack()->set_step(8);
			CheckBound(within, past, "icarus.protocol.client.Attack.step");
		}
	}

	TEST_CASE("A yaw that isn't finite is out of bounds")
	{
		ClientPacket packet;
		SUBCASE("NaN")
		{
			packet.mutable_stop()->set_yaw(
			    std::numeric_limits<float>::quiet_NaN());
		}
		SUBCASE("Infinite")
		{
			packet.mutable_stop()->set_yaw(
			    std::numeric_limits<float>::infinity());
		}
		SUBCASE("Minus infinite")
		{
			packet.mutable_stop()->set_yaw(
			    -std::numeric_limits<float>::infinity());
		}
		CheckOutOfBounds(packet, "icarus.protocol.client.Stop.yaw");
	}

	TEST_CASE("A client string with a control byte or DEL is malformed, "
	          "naming the field")
	{
		using google::protobuf::FieldDescriptor;
		// Every string of every client packet, Credentials.login and
		// password and GmCommand.text among them.
		std::set<std::string> checked;
		for (const auto *packet : Packets::PacketsOf<ClientPacket>())
		{
			const google::protobuf::Descriptor *type = packet->message_type();
			for (int i = 0; i < type->field_count(); ++i)
			{
				const FieldDescriptor *field = type->field(i);
				if (field->type() != FieldDescriptor::TYPE_STRING)
				{
					continue;
				}
				CAPTURE(field->full_name());
				checked.insert(std::string(field->full_name()));
				const auto withText = [&](const std::string &text)
				{
					ClientPacket envelope;
					google::protobuf::Message *message =
					    envelope.GetReflection()->MutableMessage(&envelope,
					                                             packet);
					message->GetReflection()->SetString(message, field, text);
					return envelope;
				};
				// A space, a tilde and a non-ASCII letter are text.
				CHECK(Decoded(withText("a ~\xc3\xab")).status ==
				      DecodeStatus::Complete);
				for (int byte = 0; byte <= 0x7f; ++byte)
				{
					if (byte >= 0x20 && byte < 0x7f)
					{
						continue;
					}
					CAPTURE(byte);
					CheckMalformed(withText(std::string("a") +
					                        static_cast<char>(byte) + "b"),
					               MalformedReason::ControlByte,
					               field->full_name());
				}
			}
		}
		// A string inside a message inside a packet would need a walk of its
		// own here.
		std::set<std::string> strings;
		for (const auto *field :
		     Packets::FieldsUnder(ClientPacket::descriptor()))
		{
			if (field->type() == FieldDescriptor::TYPE_STRING)
			{
				strings.insert(std::string(field->full_name()));
			}
		}
		CHECK(checked == strings);
		CHECK(checked.count("icarus.protocol.client.Credentials.login") == 1);
		CHECK(checked.count("icarus.protocol.client.Credentials.password") ==
		      1);
		CHECK(checked.count("icarus.protocol.client.GmCommand.text") == 1);
	}

	TEST_CASE("A server packet is bounded only by the cap")
	{
		ServerPacket packet;
		auto *spawn = packet.mutable_spawn();
		spawn->set_kind(icarus::protocol::server::Spawn::KIND_UNSPECIFIED);
		spawn->set_yaw(std::numeric_limits<float>::quiet_NaN());
		spawn->set_name(std::string(4000, 'n') + "\t\n\x01\x7f");
		const std::vector<std::uint8_t> bytes = Packets::Encoded(packet);

		ServerPacket decoded;
		const DecodeResult result =
		    icarus::protocol::Decode(bytes.data(), bytes.size(), decoded);
		CHECK(result.status == DecodeStatus::Complete);
		CHECK(result.size == bytes.size());
	}
}
