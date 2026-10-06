#pragma once

#include <icarus/protocol/Codec.h>

#include <doctest/doctest.h>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/message.h>
#include <google/protobuf/unknown_field_set.h>

#include <cstddef>
#include <cstdint>
#include <set>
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

	// Every field of `type` and of the messages inside it, at any depth.
	inline std::vector<const google::protobuf::FieldDescriptor *>
	FieldsUnder(const google::protobuf::Descriptor *type)
	{
		std::vector<const google::protobuf::FieldDescriptor *> fields;
		std::vector<const google::protobuf::Descriptor *> pending{ type };
		std::set<const google::protobuf::Descriptor *> seen{ type };
		while (!pending.empty())
		{
			const google::protobuf::Descriptor *message = pending.back();
			pending.pop_back();
			for (int i = 0; i < message->field_count(); ++i)
			{
				const google::protobuf::FieldDescriptor *field =
				    message->field(i);
				fields.push_back(field);
				const google::protobuf::Descriptor *inner =
				    field->message_type();
				if (inner != nullptr && seen.insert(inner).second)
				{
					pending.push_back(inner);
				}
			}
		}
		return fields;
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
