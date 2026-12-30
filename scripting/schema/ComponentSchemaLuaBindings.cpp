#include "ComponentSchemaLuaBindings.h"
#include "ComponentSchemaManager.h"
#include "../ParsedLuaUserTypeInfo.h"
#include <format>

namespace lua {

namespace {

[[no_return]] void ThrowTypeError(const char* expected)
{
	throw sol::error(
		std::format("expected type '{}' for this field", expected));
}

template <typename T> 
sol::object GetPlain(sol::state_view st, ComponentSchemaInstanceLuaObject& self, uint32_t fieldIndex)
{
	const T* val = self.manager->GetValue<T>(self.instanceId, fieldIndex);
	return val ? sol::make_object(st, *val) : sol::object(sol::nil);
}

void SetInt(ComponentSchemaInstanceLuaObject& self, uint32_t fieldIndex, sol::stack_object val)
{
	if (val.get_type() != sol::type::number)
	{
		ThrowTypeError("integer");
	}

	const auto d = val.as<double>();
	const auto i = static_cast<int64_t>(d);
	if (static_cast<double>(i) != d)
	{
		ThrowTypeError("non-fractional number");
	}

	if (!self.manager->SetValue(self.instanceId, fieldIndex, i))
	{
		ThrowTypeError("valid instance / field");
	}
}

void SetDouble(ComponentSchemaInstanceLuaObject& self, uint32_t fieldIndex, sol::stack_object val)
{
	if (val.get_type() != sol::type::number)
	{
		ThrowTypeError("number");
	}
	if (!self.manager->SetValue(self.instanceId, fieldIndex, val.as<double>()))
	{
		ThrowTypeError("valid instance / field");
	}
}

void SetBool(ComponentSchemaInstanceLuaObject& self, uint32_t fieldIndex, sol::stack_object val)
{
	if (val.get_type() != sol::type::boolean)
	{
		ThrowTypeError("boolean");
	}
	if (!self.manager->SetValue(self.instanceId, fieldIndex, val.as<bool>()))
	{
		ThrowTypeError("valid instance / field");
	}
}

void SetString(ComponentSchemaInstanceLuaObject& self, uint32_t fieldIndex, sol::stack_object val)
{
	if (val.get_type() != sol::type::string)
	{
		ThrowTypeError("string");
	}
	if (!self.manager->SetValue(self.instanceId, fieldIndex, val.as<std::string>()))
	{
		ThrowTypeError("valid instance / field");
	}
}

} // unnamed

void ComponentSchemaLuaBindings::RegisterInstanceLuaObject(sol::state_view state)
{
	state.new_usertype<ComponentSchemaInstanceLuaObject>("ComponentSchemaInstanceLuaObject",
		sol::no_constructor,
		sol::meta_function::index, &ComponentSchemaLuaBindings::Index,
		sol::meta_function::new_index, &ComponentSchemaLuaBindings::NewIndex);
}

void ComponentSchemaLuaBindings::RegisterComponentSchemaUserTypes(ParsedLuaUserTypeInfo& userTypeInfo, 
																  const ComponentSchemaManager& manager,
																  std::vector<Error>& errors)
{

	const auto& schemaInfo = manager.GetSchemaInfo();

	std::vector<ParsedLuaUserTypeInfo::EntryPacket> userTypePackets;
	userTypePackets.reserve(schemaInfo.SchemaCount());

	for (size_t i = 0; i < schemaInfo.SchemaCount(); ++i)
	{
		auto& packet = userTypePackets.emplace_back();
		packet.userTypeName = schemaInfo.schemaNames[i];
		packet.userTypeId = schemaInfo.schemaProxyTypeIds[i];

		for (size_t j = 0; j < schemaInfo.GetFieldCount(static_cast<ComponentSchemaID>(i)); ++j)
		{
			packet.fieldNames.emplace_back(schemaInfo.fieldNames[i][j]);
			packet.fieldMemberKinds.emplace_back(LuaUsertypeMemberKind::Field);
			packet.fieldResultTypes.emplace_back(schemaInfo.fieldTypes[i][j]);
			packet.fieldArgumentTypes.emplace_back();
		}
	}

	const auto errSize = errors.size();
	userTypeInfo.RegisterEntryPackets(std::move(userTypePackets), errors);
	if (errors.size() > errSize)
	{
		std::string errMsg = "Failed to register the following component schema user types:\n";
		for (size_t i = errSize; i < errors.size(); ++i)
		{
			errMsg += std::format("  - {} (typeId: {})\n", 
				userTypePackets[i].userTypeName, userTypePackets[i].userTypeId);
		}
	}
}

void ComponentSchemaLuaBindings::BuildBindings(sol::state_view st, 
											   const ComponentSchemaManager& manager)
{
	Clear();
	for (size_t i = 0; i < manager.SchemaCount(); ++i)
	{
		const auto schemaId = static_cast<ComponentSchemaID>(i);
		auto& schemaBinding = bindings_.emplace_back(st.create_table());

		for (size_t j = 0; j < manager.GetFieldCount(schemaId); ++j)
		{
			schemaBinding.nameToField[std::string{ manager.GetFieldName(schemaId, j) }] =
				schemaBinding.fields.size();

			schemaBinding.fields.emplace_back(MakeFieldBinding(manager, schemaId, j), j);
		}
	}
}

sol::object ComponentSchemaLuaBindings::Index(ComponentSchemaInstanceLuaObject& self, 
											  sol::stack_object key, sol::this_state ts)
{
	if (!self.IsValid())
	{
		throw sol::error("ComponentSchemaInstance is no longer valid");
	}

	const auto& schemaBinding = self.manager->GetSchemaBinding(self.instanceId);
	sol::object slot = schemaBinding.nameToField[key];
	if (!slot.valid())
	{
		throw sol::error(std::format("Unrecognized field '{}'", key.as<std::string>()));
	}

	const auto& fieldBinding = schemaBinding.fields[slot.as<uint32_t>()];
	if (!fieldBinding.get)
	{
		return sol::nil;
	}

	return fieldBinding.get(ts, self, fieldBinding.index);
}

void ComponentSchemaLuaBindings::NewIndex(ComponentSchemaInstanceLuaObject& self, 
										  sol::stack_object key, sol::stack_object val)
{
	if (!self.IsValid())
	{
		throw sol::error("ComponentSchemaInstance is no longer valid");
	}

	const auto& schemaBinding = self.manager->GetSchemaBinding(self.instanceId);
	sol::object slot = schemaBinding.nameToField[key];
	if (!slot.valid())
	{
		throw sol::error(std::format("Unrecognized field '{}'", key.as<std::string>()));
	}

	const auto& fieldBinding = schemaBinding.fields[slot.as<uint32_t>()];
	if (!fieldBinding.set)
	{
		return;
	}

	fieldBinding.set(self, fieldBinding.index, val);
}

ComponentSchemaLuaBindings::FieldBinding 
ComponentSchemaLuaBindings::MakeFieldBinding(const ComponentSchemaManager& manager, 
											 ComponentSchemaID schemaId, size_t fieldIdx) const
{
	const auto typeId = manager.GetFieldType(schemaId, fieldIdx);

	FieldBinding binding{ typeId, nullptr, nullptr};

	if (typeId == TypeInfo<int64_t>::hash32)
	{
		binding.get = &GetPlain<int64_t>;
		binding.set = &SetInt;
	}
	else if (typeId == TypeInfo<double>::hash32)
	{
		binding.get = &GetPlain<double>;
		binding.set = &SetDouble;
	}
	else if (typeId == TypeInfo<bool>::hash32)
	{
		binding.get = &GetPlain<bool>;
		binding.set = &SetBool;
	}
	else if (typeId == TypeInfo<std::string>::hash32)
	{
		binding.get = &GetPlain<std::string>;
		binding.set = &SetString;
	}
	else if (auto it = manager.GetUserTypeAccessors().find(typeId); 
		     it != manager.GetUserTypeAccessors().end())
	{
		binding.get = it->second.get;
		binding.set = it->second.set;
	}
	else
	{
		binding.get = [](sol::state_view, ComponentSchemaInstanceLuaObject&, uint32_t) 
			-> sol::object { return sol::nil; };
		binding.set = [](ComponentSchemaInstanceLuaObject&, uint32_t, sol::stack_object) 
			{ ThrowTypeError("a bound field type"); };
	}

	return binding;
}

} // lua