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
