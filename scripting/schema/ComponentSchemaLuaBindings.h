#pragma once
#include <sol/sol.hpp>
#include <vector>
#include "../../core/commonObjects.h"
#include "../../core/Result.h"

class ParsedLuaUserTypeInfo;

namespace lua {

class ComponentSchemaManager;
struct ComponentSchemaInstanceLuaObject;

class ComponentSchemaLuaBindings
{
public:
	struct FieldBinding
	{
		uint32_t index;
		sol::object(*get)(sol::state_view, struct ComponentSchemaInstanceLuaObject&, uint32_t) = nullptr;
		void       (*set)(struct ComponentSchemaInstanceLuaObject&, uint32_t, sol::stack_object) = nullptr;
	};

	struct SchemaBinding
	{
		sol::table nameToField;
		std::vector<FieldBinding> fields;
	};

	static void RegisterInstanceLuaObject(sol::state_view state);

	static void RegisterComponentSchemaUserTypes(ParsedLuaUserTypeInfo& userTypeInfo,
												 const ComponentSchemaManager& manager,
												 std::vector<Error>& errors);

	void BuildBindings(sol::state_view st, const ComponentSchemaManager& manager);

	void Clear() noexcept { bindings_.clear(); }

	const auto& operator[](uint8_t schemaId) const
	{
		return (static_cast<size_t>(schemaId) < bindings_.size())
			? bindings_[static_cast<size_t>(schemaId)]
			: Null<SchemaBinding>();
	}

private:
	static sol::object Index(ComponentSchemaInstanceLuaObject& self, sol::stack_object key,
							 sol::this_state ts);

	static void NewIndex(ComponentSchemaInstanceLuaObject& self, sol::stack_object key,
						 sol::stack_object val);

	FieldBinding MakeFieldBinding(const ComponentSchemaManager& manager,
								  uint8_t schemaId, size_t fieldIdx) const;

	std::vector<SchemaBinding> bindings_;
};




} // lua