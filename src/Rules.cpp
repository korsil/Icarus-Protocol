#include "Rules.h"

#include <icarus/protocol/options.pb.h>

// protobuf's own UTF-8 check, the one its parser runs.
#include <utf8_validity.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace icarus::protocol
{

	namespace
	{

		using google::protobuf::Descriptor;
		using google::protobuf::FieldDescriptor;
		using google::protobuf::Message;
		using google::protobuf::Reflection;

		bool IsNumber(const FieldDescriptor &field)
		{
			switch (field.cpp_type())
			{
			case FieldDescriptor::CPPTYPE_INT32:
			case FieldDescriptor::CPPTYPE_INT64:
			case FieldDescriptor::CPPTYPE_UINT32:
			case FieldDescriptor::CPPTYPE_UINT64:
			case FieldDescriptor::CPPTYPE_FLOAT:
			case FieldDescriptor::CPPTYPE_DOUBLE:
				return true;
			default:
				return false;
			}
		}

		// The value of a number field, or of element `index` of a repeated
		// one. A double holds every 32-bit integer and every float exactly.
		double NumberIn(const Message &message, const FieldDescriptor *field,
		                int index)
		{
			const Reflection *reflection = message.GetReflection();
			const bool repeated = index >= 0;
			switch (field->cpp_type())
			{
			case FieldDescriptor::CPPTYPE_INT32:
				return repeated
				           ? reflection->GetRepeatedInt32(message, field, index)
				           : reflection->GetInt32(message, field);
			case FieldDescriptor::CPPTYPE_INT64:
				return static_cast<double>(
				    repeated
				        ? reflection->GetRepeatedInt64(message, field, index)
				        : reflection->GetInt64(message, field));
			case FieldDescriptor::CPPTYPE_UINT32:
				return repeated ? reflection->GetRepeatedUInt32(message, field,
				                                                index)
				                : reflection->GetUInt32(message, field);
			case FieldDescriptor::CPPTYPE_UINT64:
				return static_cast<double>(
				    repeated
				        ? reflection->GetRepeatedUInt64(message, field, index)
				        : reflection->GetUInt64(message, field));
			case FieldDescriptor::CPPTYPE_FLOAT:
				return repeated
				           ? reflection->GetRepeatedFloat(message, field, index)
				           : reflection->GetFloat(message, field);
			default:
				return repeated ? reflection->GetRepeatedDouble(message, field,
				                                                index)
				                : reflection->GetDouble(message, field);
			}
		}

		// C0 (0x00 to 0x1F) or DEL. In valid UTF-8 these bytes are only ever
		// those characters: every byte of a longer sequence is 0x80 or more.
		bool HoldsControlByte(const std::string &text)
		{
			return std::any_of(text.begin(), text.end(),
			                   [](const char c)
			                   {
				                   const auto byte =
				                       static_cast<unsigned char>(c);
				                   return byte < 0x20 || byte == 0x7f;
			                   });
		}

	} // namespace

	Rules::Rules(const Descriptor *root, Kind kind) : kind_(kind)
	{
		std::set<const Descriptor *> filling;
		Add(root, filling);
	}

	bool Rules::Rule::Checks() const
	{
		return maxCount || maxBytes || utf8 || noControlBytes || finite ||
		       min || max || below || knownEnum;
	}

	bool Rules::Rule::Keeps(double number) const
	{
		return (!finite || std::isfinite(number)) && (!min || number >= *min) &&
		       (!max || number <= *max) && (!below || number < *below);
	}

	Rules::Rule Rules::RuleFor(const FieldDescriptor &field) const
	{
		Rule rule;
		rule.field = &field;
		if (kind_ == Kind::Text)
		{
			rule.utf8 = field.type() == FieldDescriptor::TYPE_STRING;
			return rule;
		}
		const Bounds &bounds =
		    field.options().GetExtension(icarus::protocol::bounds);
		if (field.is_repeated() && bounds.has_max_count())
		{
			rule.maxCount = bounds.max_count();
		}
		if (field.cpp_type() == FieldDescriptor::CPPTYPE_STRING &&
		    bounds.has_max_bytes())
		{
			rule.maxBytes = bounds.max_bytes();
		}
		rule.noControlBytes = field.type() == FieldDescriptor::TYPE_STRING;
		if (IsNumber(field))
		{
			rule.finite = field.cpp_type() == FieldDescriptor::CPPTYPE_FLOAT ||
			              field.cpp_type() == FieldDescriptor::CPPTYPE_DOUBLE;
			if (bounds.has_min())
			{
				rule.min = bounds.min();
			}
			if (bounds.has_max())
			{
				rule.max = bounds.max();
			}
			if (bounds.has_below())
			{
				rule.below = bounds.below();
			}
		}
		rule.knownEnum = field.cpp_type() == FieldDescriptor::CPPTYPE_ENUM;
		return rule;
	}

	bool Rules::Add(const Descriptor *type,
	                std::set<const Descriptor *> &filling)
	{
		// A type inside itself: its table isn't done, so walk into it.
		if (filling.count(type) != 0)
		{
			return true;
		}
		if (const auto done = tables_.find(type); done != tables_.end())
		{
			return !done->second.empty();
		}
		filling.insert(type);
		std::vector<Rule> rules;
		for (int i = 0; i < type->field_count(); ++i)
		{
			const FieldDescriptor *field = type->field(i);
			const Rule rule = RuleFor(*field);
			const bool inside = field->message_type() != nullptr &&
			                    Add(field->message_type(), filling);
			if (inside || rule.Checks())
			{
				rules.push_back(rule);
			}
		}
		filling.erase(type);
		const bool checked = !rules.empty();
		tables_.emplace(type, std::move(rules));
		return checked;
	}

	Rules::Breach Rules::Broken(const Message &message) const
	{
		const auto table = tables_.find(message.GetDescriptor());
		if (table == tables_.end())
		{
			return {};
		}
		const Reflection *reflection = message.GetReflection();
		for (const Rule &rule : table->second)
		{
			const FieldDescriptor *field = rule.field;
			if (field->is_repeated())
			{
				const int count = reflection->FieldSize(message, field);
				if (rule.maxCount &&
				    static_cast<std::size_t>(count) > *rule.maxCount)
				{
					return { field, MalformedReason::OutOfBounds };
				}
				for (int i = 0; i < count; ++i)
				{
					if (const Breach broken = Broken(rule, message, i);
					    broken.field != nullptr)
					{
						return broken;
					}
				}
				continue;
			}
			if (field->message_type() != nullptr &&
			    !reflection->HasField(message, field))
			{
				continue;
			}
			if (const Breach broken = Broken(rule, message, -1);
			    broken.field != nullptr)
			{
				return broken;
			}
		}
		return {};
	}

	// `index` is the element of a repeated field, or -1 for a singular one.
	Rules::Breach Rules::Broken(const Rule &rule, const Message &message,
	                            int index) const
	{
		const FieldDescriptor *field = rule.field;
		const Reflection *reflection = message.GetReflection();
		const bool repeated = index >= 0;
		switch (field->cpp_type())
		{
		case FieldDescriptor::CPPTYPE_MESSAGE:
			return Broken(
			    repeated ? reflection->GetRepeatedMessage(message, field, index)
			             : reflection->GetMessage(message, field));
		case FieldDescriptor::CPPTYPE_STRING:
		{
			std::string scratch;
			const std::string &value =
			    repeated
			        ? reflection->GetRepeatedStringReference(message, field,
			                                                 index, &scratch)
			        : reflection->GetStringReference(message, field, &scratch);
			if (rule.maxBytes && value.size() > *rule.maxBytes)
			{
				return { field, MalformedReason::OutOfBounds };
			}
			if (rule.utf8 && !utf8_range::IsStructurallyValid(value))
			{
				return { field, MalformedReason::ParseFailure };
			}
			if (rule.noControlBytes && HoldsControlByte(value))
			{
				return { field, MalformedReason::ControlByte };
			}
			return {};
		}
		case FieldDescriptor::CPPTYPE_ENUM:
		{
			const int value =
			    repeated
			        ? reflection->GetRepeatedEnumValue(message, field, index)
			        : reflection->GetEnumValue(message, field);
			const bool known =
			    value != 0 &&
			    field->enum_type()->FindValueByNumber(value) != nullptr;
			if (rule.knownEnum && !known)
			{
				return { field, MalformedReason::OutOfBounds };
			}
			return {};
		}
		default:
			if (IsNumber(*field) &&
			    !rule.Keeps(NumberIn(message, field, index)))
			{
				return { field, MalformedReason::OutOfBounds };
			}
			return {};
		}
	}

} // namespace icarus::protocol
