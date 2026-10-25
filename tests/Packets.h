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
#include <type_traits>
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

	inline void FillEveryField(google::protobuf::Message &message,
	                           const std::string &text);

	// Sets `field` of `message` to a value other than its default, or adds
	// one if it is repeated. Strings get `text`.
	inline void FillField(google::protobuf::Message &message,
	                      const google::protobuf::FieldDescriptor *field,
	                      const std::string &text)
	{
		using google::protobuf::FieldDescriptor;
		const google::protobuf::Reflection *reflection =
		    message.GetReflection();
		const bool repeated = field->is_repeated();
		switch (field->cpp_type())
		{
		case FieldDescriptor::CPPTYPE_INT32:
			if (repeated)
			{
				reflection->AddInt32(&message, field, -1);
			}
			else
			{
				reflection->SetInt32(&message, field, -1);
			}
			break;
		case FieldDescriptor::CPPTYPE_INT64:
			if (repeated)
			{
				reflection->AddInt64(&message, field, -1);
			}
			else
			{
				reflection->SetInt64(&message, field, -1);
			}
			break;
		case FieldDescriptor::CPPTYPE_UINT32:
			if (repeated)
			{
				reflection->AddUInt32(&message, field, 1);
			}
			else
			{
				reflection->SetUInt32(&message, field, 1);
			}
			break;
		case FieldDescriptor::CPPTYPE_UINT64:
			if (repeated)
			{
				reflection->AddUInt64(&message, field, 1);
			}
			else
			{
				reflection->SetUInt64(&message, field, 1);
			}
			break;
		case FieldDescriptor::CPPTYPE_FLOAT:
			if (repeated)
			{
				reflection->AddFloat(&message, field, 90.5f);
			}
			else
			{
				reflection->SetFloat(&message, field, 90.5f);
			}
			break;
		case FieldDescriptor::CPPTYPE_BOOL:
			if (repeated)
			{
				reflection->AddBool(&message, field, true);
			}
			else
			{
				reflection->SetBool(&message, field, true);
			}
			break;
		case FieldDescriptor::CPPTYPE_ENUM:
		{
			// The last value: 0 is unspecified, and a packet's enums have more.
			const google::protobuf::EnumDescriptor *type = field->enum_type();
			const int value = type->value(type->value_count() - 1)->number();
			if (repeated)
			{
				reflection->AddEnumValue(&message, field, value);
			}
			else
			{
				reflection->SetEnumValue(&message, field, value);
			}
			break;
		}
		case FieldDescriptor::CPPTYPE_STRING:
		{
			const std::string value =
			    field->type() == FieldDescriptor::TYPE_BYTES
			        ? std::string("\x00\xff", 2)
			        : text;
			if (repeated)
			{
				reflection->AddString(&message, field, value);
			}
			else
			{
				reflection->SetString(&message, field, value);
			}
			break;
		}
		case FieldDescriptor::CPPTYPE_MESSAGE:
			FillEveryField(repeated
			                   ? *reflection->AddMessage(&message, field)
			                   : *reflection->MutableMessage(&message, field),
			               text);
			break;
		default:
			FAIL("No value to fill " << field->full_name() << " with");
		}
	}

	// Sets every field of `message`, and of the messages inside it, to a value
	// other than its default, so each one is on the wire. Repeated fields get
	// two elements, and strings get `text`.
	inline void FillEveryField(google::protobuf::Message &message,
	                           const std::string &text)
	{
		const google::protobuf::Descriptor *type = message.GetDescriptor();
		for (int i = 0; i < type->field_count(); ++i)
		{
			const google::protobuf::FieldDescriptor *field = type->field(i);
			for (int n = field->is_repeated() ? 2 : 1; n > 0; --n)
			{
				FillField(message, field, text);
			}
		}
	}

	// An envelope holding `packet`, one of PacketsOf<Envelope>(), with every
	// field filled. Its strings hold a non-ASCII letter, and a server
	// packet's a line break too, so a test that prints a packet sees both.
	// Decode refuses a line break in a client string.
	template <typename Envelope>
	Envelope Filled(const google::protobuf::FieldDescriptor *packet)
	{
		Envelope envelope;
		FillEveryField(
		    *envelope.GetReflection()->MutableMessage(&envelope, packet),
		    std::is_same_v<Envelope, icarus::protocol::client::ClientPacket>
		        ? "T\xc3\xabst"
		        : "T\xc3\xabst\n");
		return envelope;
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
