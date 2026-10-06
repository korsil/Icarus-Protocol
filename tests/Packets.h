#pragma once

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>
#include <google/protobuf/unknown_field_set.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Packets
{

	// The packets an envelope can hold: the fields of its oneof, whose numbers
	// are the packet ids.
	template <typename Envelope>
	std::vector<const google::protobuf::FieldDescriptor *> PacketsOf()
	{
		const google::protobuf::OneofDescriptor *oneof =
		    Envelope::descriptor()->FindOneofByName("packet");
		REQUIRE(oneof != nullptr);
		std::vector<const google::protobuf::FieldDescriptor *> packets;
		for (int i = 0; i < oneof->field_count(); ++i)
		{
			packets.push_back(oneof->field(i));
		}
		return packets;
	}

	// Grows `envelope` to exactly `size` bytes with an unknown field inside
	// `packet`, the packet it holds. Decoders skip unknown fields inside a
	// known packet.
	inline void PadTo(const google::protobuf::Message &envelope,
	                  google::protobuf::Message &packet, std::size_t size)
	{
		google::protobuf::UnknownFieldSet *unknown =
		    packet.GetReflection()->MutableUnknownFields(&packet);
		REQUIRE(envelope.ByteSizeLong() <= size);
		// Starts too long by the bytes the padding's tag and the longer
		// lengths inside the envelope add.
		for (std::size_t padding = size - envelope.ByteSizeLong();
		     envelope.ByteSizeLong() > size || unknown->empty(); --padding)
		{
			unknown->Clear();
			unknown->AddLengthDelimited(15, std::string(padding, 'x'));
		}
		REQUIRE(envelope.ByteSizeLong() == size);
	}

	template <typename Envelope>
	std::vector<std::uint8_t> Encoded(const Envelope &envelope)
	{
		std::string encoded;
		REQUIRE(icarus::protocol::Encode(envelope, encoded));
		return { encoded.begin(), encoded.end() };
	}

} // namespace Packets
