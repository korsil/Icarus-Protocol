#include "Rules.h"

#include <icarus/protocol/options.pb.h>

#include <string>

namespace icarus::protocol
{

	using google::protobuf::Descriptor;
	using google::protobuf::FieldDescriptor;
	using google::protobuf::Message;
	using google::protobuf::Reflection;

	Rules::Rules(const Descriptor *root)
	{
		std::set<const Descriptor *> filling;
		Add(root, filling);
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
			const Bounds &bounds =
			    field->options().GetExtension(icarus::protocol::bounds);
			Rule rule{ field, {} };
			bool checked = false;
			if (field->cpp_type() == FieldDescriptor::CPPTYPE_STRING &&
			    bounds.has_max_bytes())
			{
				rule.maxBytes = bounds.max_bytes();
				checked = true;
			}
			if (field->message_type() != nullptr &&
			    Add(field->message_type(), filling))
			{
				checked = true;
			}
			if (checked)
			{
				rules.push_back(rule);
			}
		}
		filling.erase(type);
		const bool checked = !rules.empty();
		tables_.emplace(type, std::move(rules));
		return checked;
	}

	const FieldDescriptor *Rules::Broken(const Message &message) const
	{
		const auto table = tables_.find(message.GetDescriptor());
		if (table == tables_.end())
		{
			return nullptr;
		}
		const Reflection *reflection = message.GetReflection();
		for (const Rule &rule : table->second)
		{
			const FieldDescriptor *field = rule.field;
			if (field->message_type() != nullptr &&
			    !reflection->HasField(message, field))
			{
				continue;
			}
			if (const FieldDescriptor *broken = Broken(rule, message, -1))
			{
				return broken;
			}
		}
		return nullptr;
	}

	// `index` is the element of a repeated field, or -1 for a singular one.
	const FieldDescriptor *
	Rules::Broken(const Rule &rule, const Message &message, int index) const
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
			return rule.maxBytes && value.size() > *rule.maxBytes ? field
			                                                      : nullptr;
		}
		default:
			return nullptr;
		}
	}

} // namespace icarus::protocol
