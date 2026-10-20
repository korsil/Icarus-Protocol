#include "Packets.h"

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>

#include <map>
#include <set>
#include <vector>

namespace
{

	using icarus::protocol::Accepts;
	using icarus::protocol::PacketName;
	using icarus::protocol::Phase;
	using icarus::protocol::PHASE_AUTH;
	using icarus::protocol::PHASE_HELLO;
	using icarus::protocol::PHASE_LOGIN;
	using icarus::protocol::Phase_Name;
	using icarus::protocol::PHASE_SELECT;
	using icarus::protocol::PHASE_UNSPECIFIED;
	using icarus::protocol::PHASE_WORLD;
	using icarus::protocol::PHASE_WORLD_ENTRY;
	using icarus::protocol::client::ClientPacket;

	// Every phase the schema declares, unspecified left out.
	std::vector<Phase> Phases()
	{
		const google::protobuf::EnumDescriptor *type =
		    icarus::protocol::Phase_descriptor();
		std::vector<Phase> phases;
		for (int i = 0; i < type->value_count(); ++i)
		{
			const int phase = type->value(i)->number();
			if (phase != PHASE_UNSPECIFIED)
			{
				phases.push_back(static_cast<Phase>(phase));
			}
		}
		return phases;
	}

	ClientPacket::PacketCase
	IdOf(const google::protobuf::FieldDescriptor *packet)
	{
		return static_cast<ClientPacket::PacketCase>(packet->number());
	}

} // namespace

TEST_SUITE("unit")
{
	TEST_CASE("Each phase accepts the packets in its row of the phase table, "
	          "and no other")
	{
		// The slice's phase table: korsil/ReIcarus#4, with the world row of
		// korsil/ReIcarus#14 and korsil/ReIcarus#26.
		const std::map<Phase, std::set<ClientPacket::PacketCase>> table{
			{ PHASE_HELLO, { ClientPacket::kHello } },
			{ PHASE_AUTH, { ClientPacket::kCredentials, ClientPacket::kPing } },
			{ PHASE_LOGIN, { ClientPacket::kLogin, ClientPacket::kPing } },
			{ PHASE_SELECT,
			  { ClientPacket::kCharacterSelect, ClientPacket::kPing } },
			{ PHASE_WORLD_ENTRY,
			  { ClientPacket::kWorldReady, ClientPacket::kPing } },
			{ PHASE_WORLD,
			  { ClientPacket::kMove, ClientPacket::kStop, ClientPacket::kAttack,
			    ClientPacket::kHit, ClientPacket::kTarget,
			    ClientPacket::kRestart, ClientPacket::kGmCommand,
			    ClientPacket::kPing } },
		};

		std::set<Phase> phases;
		for (const auto &row : table)
		{
			phases.insert(row.first);
		}
		const std::vector<Phase> declared = Phases();
		CHECK(std::set<Phase>(declared.begin(), declared.end()) == phases);

		for (const auto &row : table)
		{
			CAPTURE(Phase_Name(row.first));
			for (const auto *packet : Packets::PacketsOf<ClientPacket>())
			{
				CAPTURE(PacketName(IdOf(packet)));
				CHECK(Accepts(row.first, IdOf(packet)) ==
				      (row.second.count(IdOf(packet)) != 0));
			}
		}
	}

	TEST_CASE("Every client packet is accepted in some phase")
	{
		// A packet that no phase accepts could never be sent.
		for (const auto *packet : Packets::PacketsOf<ClientPacket>())
		{
			CAPTURE(PacketName(IdOf(packet)));
			bool accepted = false;
			for (const Phase phase : Phases())
			{
				accepted = accepted || Accepts(phase, IdOf(packet));
			}
			CHECK(accepted);
		}
	}

	TEST_CASE("No phase drops a packet in the slice")
	{
		// dropped_in is for packets still in flight from the phase before,
		// which warp brings.
		for (const auto *packet : Packets::PacketsOf<ClientPacket>())
		{
			CAPTURE(PacketName(IdOf(packet)));
			CHECK(packet->options().ExtensionSize(
			          icarus::protocol::dropped_in) == 0);
		}
	}

	TEST_CASE("No phase accepts no packet or an unknown packet id")
	{
		for (const Phase phase : Phases())
		{
			CAPTURE(Phase_Name(phase));
			CHECK_FALSE(Accepts(phase, ClientPacket::PACKET_NOT_SET));
			// 99 is in the unused ids 16-99, and 2047 in the last free block.
			CHECK_FALSE(
			    Accepts(phase, static_cast<ClientPacket::PacketCase>(99)));
			CHECK_FALSE(
			    Accepts(phase, static_cast<ClientPacket::PacketCase>(2047)));
		}
	}

	TEST_CASE("The unspecified phase, and one the schema doesn't declare, "
	          "accept no packet")
	{
		for (const auto *packet : Packets::PacketsOf<ClientPacket>())
		{
			CAPTURE(PacketName(IdOf(packet)));
			CHECK_FALSE(Accepts(PHASE_UNSPECIFIED, IdOf(packet)));
			CHECK_FALSE(Accepts(static_cast<Phase>(99), IdOf(packet)));
		}
	}

	TEST_CASE("Hello is accepted only in hello")
	{
		for (const Phase phase : Phases())
		{
			CAPTURE(Phase_Name(phase));
			CHECK(Accepts(phase, ClientPacket::kHello) ==
			      (phase == PHASE_HELLO));
		}
	}

	TEST_CASE("Ping is accepted in every phase after hello")
	{
		for (const Phase phase : Phases())
		{
			CAPTURE(Phase_Name(phase));
			CHECK(Accepts(phase, ClientPacket::kPing) ==
			      (phase != PHASE_HELLO));
		}
	}
}
