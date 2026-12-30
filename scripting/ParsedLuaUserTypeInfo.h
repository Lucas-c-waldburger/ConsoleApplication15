#pragma once
#include <sol/sol.hpp>
#include "LuaNativeTypeIdUtils.h"
#include "../core/Result.h"
#include "../core/Dictionary.h"
#include "../core/TypeInfo.h"
#include "../core/TypeUtils.h"
#include "../core/FuncTraits.h"
#include "../core/SOAConcepts.h"
#include "../core/QualifiedTypeIdentity.h"

namespace detail {

template <typename T> struct member_ptr_ret_type;

template <typename Class, typename T>
struct member_ptr_ret_type<T Class::*> { using type = T; };

template <typename> struct is_sol_property;

template <typename R, typename W>
struct is_sol_property<sol::property_wrapper<R, W>> : std::true_type {};

template <typename> struct sol_property_getter;

template <typename R, typename W>
struct sol_property_getter<sol::property_wrapper<R, W>>
{
	using type = std::remove_cvref_t<typename func_traits<R>::return_type>;
};

template <typename> struct is_sol_overload;

template <typename...Fs>
struct is_sol_overload<sol::overload_set<Fs...>> : std::true_type {};

template <typename T>
struct is_sol_constructors : std::false_type {};

template <typename...Args>
struct is_sol_constructors<sol::constructors<Args...>> : std::true_type {};

template <typename T, typename Fn, typename = void>
struct is_lambda_based_method : std::false_type {};

template <typename T, typename Fn>
struct is_lambda_based_method<T, Fn, std::void_t<decltype(&Fn::operator())>>
{
	using traits = func_traits<Fn>;

	template <typename F, size_t I, typename U> 
	static constexpr bool arg_is_v = std::same_as<
		std::remove_cvref_t<typename traits::template arg_at<I>>, 
		std::remove_cvref_t<U>
	>;

	static constexpr bool value = [] {
		if constexpr (traits::argCount > 0)
		{
			if constexpr (arg_is_v<Fn, 0, sol::this_state>)
			{
				if constexpr (traits::argCount > 1)
				{
					return arg_is_v<Fn, 1, T>;
				}
				else
				{
					return false;
				}
			}
			else
			{
				return arg_is_v<Fn, 0, T>;
			}
		}
		else
		{
			return false;
		}
	}();
};

template <typename T>
static constexpr uint32_t GetResolvedLuaTypeId()
{
	if constexpr (IsNativeLuaType<T>())
	{
		return GetNativeLuaTypeId<T>();
	}
	else
	{
		return TypeInfo<T>::hash32;
	}
}

} // detail

template <typename V> concept SomeSolProperty =
detail::is_sol_property<std::remove_cvref_t<V>>::value;

template <typename V> concept SomeSolOverload =
detail::is_sol_overload<std::remove_cvref_t<V>>::value;

template <typename V> concept SomeSolConstructors =
detail::is_sol_constructors<std::remove_cvref_t<V>>::value;

template <typename V> concept ConvertibleToStringView = 
std::convertible_to<std::remove_cvref_t<V>, std::string_view>;

template <typename T, typename V> concept SomeLambdaBasedMethod = 
detail::is_lambda_based_method<T, V>::value;

enum class LuaUsertypeMemberKind
{
	Field,
	Method,
	Property,
	Overload,
	Constructor
};

template <typename T, typename V>
inline constexpr LuaUsertypeMemberKind GetLuaUsertypeMemberKind()
{
	using ObjType = std::remove_cvref_t<T>;
	using ValueType = std::remove_cvref_t<V>;

	if constexpr (std::is_member_object_pointer_v<ValueType>)
	{
		return LuaUsertypeMemberKind::Field;
	}
	else if constexpr (std::is_member_function_pointer_v<ValueType>)
	{
		return LuaUsertypeMemberKind::Method;
	}
	else if constexpr (SomeSolProperty<ValueType>)
	{
		return LuaUsertypeMemberKind::Property;
	}
	else if constexpr (SomeLambdaBasedMethod<ObjType, ValueType>)
	{
		return LuaUsertypeMemberKind::Method;
	}
	else if constexpr (SomeSolOverload<ValueType>)
	{
		return LuaUsertypeMemberKind::Overload;
	}
	else
	{
		return LuaUsertypeMemberKind::Field;
	}
}

template <typename> struct extracted_ctor_args;

template <typename C, typename...Args>
struct extracted_ctor_args<C(Args...)> { using type = std::tuple<Args...>; };

template <typename T> using extracted_ctor_args_t = extracted_ctor_args<T>::type;

namespace detail {

template <size_t I, typename Ctor>
inline void fill_one_ctor_arg(std::vector<uint32_t>& ids)
{
	using ArgType = std::remove_cvref_t<
		std::tuple_element_t<I, extracted_ctor_args_t<Ctor>>
	>;

	if constexpr (IsNativeLuaType<ArgType>())
	{
		ids.emplace_back(GetNativeLuaTypeId<ArgType>());
	}
	else
	{
		ids.emplace_back(TypeInfo<ArgType>::hash32);
	}
}

template <typename Ctor, size_t...Is>
inline void fill_ctor_args(std::index_sequence<Is...>, std::vector<uint32_t>& ids)
{
	((fill_one_ctor_arg<Is, Ctor>(ids)), ...);
}

} // detail

template <typename Class, typename Fn, size_t I>
consteval bool ShouldAddArgumentTypeId()
{
	using ArgType = std::remove_cvref_t<typename func_traits<Fn>::template arg_at<I>>;

	if constexpr (std::is_same_v<ArgType, sol::this_state>)
	{
		return false;
	}
	else if constexpr (std::is_member_function_pointer_v<std::remove_cvref_t<Fn>>)
	{
		// member function pointers never list the object among their arguments
		return true;
	}
	else if constexpr (std::is_same_v<std::remove_cv_t<std::remove_pointer_t<ArgType>>, Class>)
	{
		if constexpr (I == 0)
		{
			return false;
		}
		else if constexpr (I == 1)
		{
			using FirstArgType =
				std::remove_cvref_t<typename func_traits<Fn>::template arg_at<0>>;

			return !std::is_same_v<FirstArgType, sol::this_state>;
		}
		else
		{
			return true;
		}
	}
	else
	{
		return true;
	}
}

template <typename, typename>
struct add_lua_usertype_constructors;

template <typename Class, typename...Ctors>
struct add_lua_usertype_constructors<Class, sol::constructors<Ctors...>>
{
	static void call(std::vector<std::string>& fieldNames,
					 std::vector<LuaUsertypeMemberKind>& memberKinds,
					 std::vector<std::vector<uint32_t>>& argTypeIds,
					 std::vector<uint32_t>& resultTypeIds)
	{
		static constexpr auto impl = []<typename Ctor>(std::vector<std::string>& fieldNames,
													   std::vector<LuaUsertypeMemberKind>& memberKinds,
													   std::vector<std::vector<uint32_t>>& argTypeIds,
													   std::vector<uint32_t>& resultTypeIds)
		{
			fieldNames.emplace_back("new");
			memberKinds.emplace_back(LuaUsertypeMemberKind::Constructor);
			resultTypeIds.emplace_back(TypeInfo<Class>::hash32);
			
			argTypeIds.emplace_back();
			static constexpr size_t argCount = std::tuple_size_v<extracted_ctor_args_t<Ctor>>;
			detail::fill_ctor_args<Ctor>(std::make_index_sequence<argCount>{}, argTypeIds.back());
		};

		((impl.template operator()<Ctors>(
			fieldNames, memberKinds, argTypeIds, resultTypeIds)
		), ...);
	}
};

template <typename Class, typename CtorPack>
inline void FillLuaUsertypeConstructors(std::vector<std::string>& fieldNames,
								        std::vector<LuaUsertypeMemberKind>& memberKinds,
								        std::vector<std::vector<uint32_t>>& argTypeIds,
								        std::vector<uint32_t>& resultTypeIds)
{
	add_lua_usertype_constructors<Class, CtorPack>::call(
		fieldNames, memberKinds, argTypeIds, resultTypeIds);
}

template <typename Class, typename V>
inline void FillLuaUsertypeFieldArgumentTypeIds(std::vector<uint32_t>& argTypeIds)
{
	using ValueType = std::remove_cvref_t<V>;

	if constexpr (HasFuncTraits<ValueType>)
	{
		static constexpr size_t argCount = func_traits<ValueType>::argCount;

		if constexpr (argCount == 0)
		{
			return;
		}
		else
		{
			argTypeIds.reserve(argCount);

			static constexpr auto fillOne = []<size_t I>(std::vector<uint32_t>& ids) {
				using ArgType = std::remove_cvref_t<
					typename func_traits<ValueType>::template arg_at<I>
				>;

				if constexpr (ShouldAddArgumentTypeId<Class, ValueType, I>())
				{
					if constexpr (IsNativeLuaType<ArgType>())
					{
						ids.emplace_back(GetNativeLuaTypeId<ArgType>());
					}
					else
					{
						ids.emplace_back(TypeInfo<ArgType>::hash32);
					}
				}
			};

			[]<size_t...Is>(std::vector<uint32_t>& ids, std::index_sequence<Is...>) {
				(fillOne.template operator()<Is>(ids), ...);
			}(argTypeIds, std::make_index_sequence<argCount>());
		}
	}
}

template <typename V>
inline constexpr uint32_t GetLuaUsertypeFieldResultType()
{
	using ValueType = std::remove_cvref_t<V>;

	if constexpr (std::is_member_object_pointer_v<ValueType>)
	{
		using MemberType = std::remove_cvref_t<
			typename detail::member_ptr_ret_type<ValueType>::type>;

		return detail::GetResolvedLuaTypeId<MemberType>();
	}
	else if constexpr (SomeSolProperty<ValueType>)
	{
		using GetterRetType = std::remove_cvref_t<
			typename detail::sol_property_getter<ValueType>::type>;

		return detail::GetResolvedLuaTypeId<GetterRetType>();
	}
	else if constexpr (HasFuncTraits<ValueType>)
	{
		using FnRetType = typename func_traits<ValueType>::return_type;

		return detail::GetResolvedLuaTypeId<FnRetType>();
	}
	else
	{
		return kInvalidLuaTypeId;
	}
}

template <typename, typename>
struct add_lua_usertype_overloads;

template <typename Class, typename...Fns>
struct add_lua_usertype_overloads<Class, sol::overload_set<Fns...>>
{
	static void call(std::string_view fnName,
					 std::vector<std::string>& fieldNames,
					 std::vector<LuaUsertypeMemberKind>& memberKinds,
					 std::vector<std::vector<uint32_t>>& argTypeIds,
					 std::vector<uint32_t>& resultTypeIds)
	{
		static constexpr auto impl = []<typename Fn>(
			std::string_view fnName,
			std::vector<std::string>& fieldNames,
			std::vector<LuaUsertypeMemberKind>& memberKinds,
			std::vector<std::vector<uint32_t>>& argTypeIds,
			std::vector<uint32_t>& resultTypeIds)
		{
			fieldNames.emplace_back(fnName);
			memberKinds.emplace_back(LuaUsertypeMemberKind::Overload);

			argTypeIds.emplace_back();
			FillLuaUsertypeFieldArgumentTypeIds<Class, Fn>(argTypeIds.back());
			resultTypeIds.emplace_back(GetLuaUsertypeFieldResultType<Fn>());
		};

		((impl.template operator()<Fns>(
			fnName, fieldNames, memberKinds, argTypeIds, resultTypeIds)
		), ...);
	}
};

template <typename Class, typename OverloadPack>
inline void FillLuaUsertypeOverloads(std::string_view fnName,
									 std::vector<std::string>& fieldNames,
									 std::vector<LuaUsertypeMemberKind>& memberKinds,
									 std::vector<std::vector<uint32_t>>& argTypeIds,
									 std::vector<uint32_t>& resultTypeIds)
{
	add_lua_usertype_overloads<Class, OverloadPack>::call(
		fnName, fieldNames, memberKinds, argTypeIds, resultTypeIds);
}

namespace detail {

template <typename T, typename...Args> struct parse_lua_usertype_members;

template <typename T>
struct parse_lua_usertype_members<T>
{
	static void call(std::vector<std::string>&,
					 std::vector<LuaUsertypeMemberKind>&,
					 std::vector<std::vector<uint32_t>>&,
					 std::vector<uint32_t>&) {}
};

template <typename T, typename K>
struct parse_lua_usertype_members<T, K>
{
	static void call(std::vector<std::string>&,
					 std::vector<LuaUsertypeMemberKind>&, 
					 std::vector<std::vector<uint32_t>>&, 
					 std::vector<uint32_t>&, const K&) 
	{
		static_assert(!ConvertibleToStringView<K>);
	}
};

template <typename T, typename K, typename V, typename...Rest>
struct parse_lua_usertype_members<T, K, V, Rest...>
{
	static void call(std::vector<std::string>& fieldNames,
		std::vector<LuaUsertypeMemberKind>& memberKinds,
		std::vector<std::vector<uint32_t>>& argTypeIds,
		std::vector<uint32_t>& resultTypeIds,
		const K& k, const V& v, const Rest&...rest)
	{
		if constexpr (ConvertibleToStringView<K>)
		{
			static_assert(!ConvertibleToStringView<V>);

			if constexpr (SomeSolOverload<V>)
			{
				FillLuaUsertypeOverloads<T, std::remove_cvref_t<V>>(std::string_view{ k }, fieldNames, memberKinds,
											   argTypeIds, resultTypeIds);
			}
			else
			{
				fieldNames.emplace_back(k);
				memberKinds.emplace_back(GetLuaUsertypeMemberKind<T, V>());
				argTypeIds.emplace_back();
				FillLuaUsertypeFieldArgumentTypeIds<T, V>(argTypeIds.back());
				resultTypeIds.emplace_back(GetLuaUsertypeFieldResultType<V>());
			}
		}
		else if constexpr (SomeSolConstructors<K>)
		{
			FillLuaUsertypeConstructors<T, K>(fieldNames, memberKinds,
											  argTypeIds, resultTypeIds);
		}

		if constexpr (ConvertibleToStringView<V>)
		{
			parse_lua_usertype_members<T, V, Rest...>::call(
				fieldNames, memberKinds, argTypeIds, resultTypeIds, v, rest...);
		}
		else
		{
			parse_lua_usertype_members<T, Rest...>::call(
				fieldNames, memberKinds, argTypeIds, resultTypeIds, rest...);
		}
	}
};

} // detail

class ParsedLuaUserTypeInfo
{
public:
	struct DataIndex
	{
		size_t value;

		constexpr bool IsValid() const noexcept
		{
			return value != std::numeric_limits<size_t>::max();
		}
		constexpr operator size_t() const noexcept
		{
			return value;
		}
	};

	struct EntryPacket
	{
		std::string userTypeName;
		std::vector<std::string> fieldNames;
		std::vector<LuaUsertypeMemberKind> fieldMemberKinds;
		std::vector<uint32_t> fieldResultTypes;
		std::vector<std::vector<uint32_t>> fieldArgumentTypes;
		uint32_t userTypeId = kInvalidLuaTypeId;
	};

	ParsedLuaUserTypeInfo() = default;
	~ParsedLuaUserTypeInfo() = default;
	ParsedLuaUserTypeInfo(const ParsedLuaUserTypeInfo&) = delete;
	ParsedLuaUserTypeInfo& operator=(const ParsedLuaUserTypeInfo&) = delete;
	ParsedLuaUserTypeInfo(ParsedLuaUserTypeInfo&& other) noexcept :
		userTypeNames_(std::move(other.userTypeNames_)),
		userTypeIds_(std::move(other.userTypeIds_)),
		userTypeFieldNames_(std::move(other.userTypeFieldNames_)),
		userTypeFieldMemberKinds_(std::move(other.userTypeFieldMemberKinds_)),
		userTypeFieldArgumentTypeIds_(std::move(other.userTypeFieldArgumentTypeIds_)),
		userTypeFieldResultTypeIds_(std::move(other.userTypeFieldResultTypeIds_))
	{
		other.userTypeNameToDataIndex_.clear();
		other.userTypeIdToDataIndex_.clear();

		Commit();
	}
	ParsedLuaUserTypeInfo& operator=(ParsedLuaUserTypeInfo&& other) noexcept
	{
		if (this == &other) { return *this; }

		userTypeNames_ = std::move(other.userTypeNames_);
		userTypeIds_ = std::move(other.userTypeIds_);
		userTypeFieldNames_ = std::move(other.userTypeFieldNames_);
		userTypeFieldMemberKinds_ = std::move(other.userTypeFieldMemberKinds_);
		userTypeFieldArgumentTypeIds_ = std::move(other.userTypeFieldArgumentTypeIds_);
		userTypeFieldResultTypeIds_ = std::move(other.userTypeFieldResultTypeIds_);

		other.userTypeNameToDataIndex_.clear();
		other.userTypeIdToDataIndex_.clear();

		Commit();

		return *this;
	}

	DataIndex GetDataIndex(uint32_t typeId) const
	{
		auto it = userTypeIdToDataIndex_.find(typeId);

		return (it != userTypeIdToDataIndex_.end())
			? DataIndex{ it->second }
			: DataIndex{ std::numeric_limits<size_t>::max() };
	}
	DataIndex GetDataIndex(std::string_view userTypeName) const
	{
		auto it = userTypeNameToDataIndex_.find(userTypeName);

		return (it != userTypeNameToDataIndex_.end())
			? DataIndex{ it->second }
			: DataIndex{ std::numeric_limits<size_t>::max() };
	}
	template <typename T> requires std::same_as<raw_type_t<T>, T>
	DataIndex GetDataIndex() const
	{
		return GetDataIndex(TypeInfo<T>::hash32);
	}

	const std::vector<std::string>&
	GetAllUserTypeNames() const { return userTypeNames_; }

	const std::vector<uint32_t>&
	GetAllUserTypeIds() const { return userTypeIds_; }

	const std::vector<std::vector<std::string>>&
	GetAllUserTypeFieldNames() const { return userTypeFieldNames_; }

	const std::vector<std::vector<LuaUsertypeMemberKind>>&
	GetAllUserTypeFieldMemberKinds() const { return userTypeFieldMemberKinds_; }
	
	const std::vector<std::vector<std::vector<uint32_t>>>&
	GetAllUserTypeFieldArgumentTypeIds() const { return userTypeFieldArgumentTypeIds_; }

	const std::vector<std::vector<uint32_t>>&
	GetAllUserTypeFieldResultTypeIds() const { return userTypeFieldResultTypeIds_; }

	const std::string& GetUserTypeName(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeNames_.size())
		{
			return userTypeNames_[idx.value];
		}
		return Null<std::string>();
	}
	uint32_t GetUserTypeId(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeIds_.size())
		{
			return userTypeIds_[idx.value];
		}
		return kInvalidLuaTypeId;
	}
	const std::vector<std::string>& GetUserTypeFieldNames(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeFieldNames_.size())
		{
			return userTypeFieldNames_[idx.value];
		}
		return Null<std::vector<std::string>>();
	}
	const std::vector<LuaUsertypeMemberKind>& GetUserTypeFieldMemberKinds(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeFieldMemberKinds_.size())
		{
			return userTypeFieldMemberKinds_[idx.value];
		}
		return Null<std::vector<LuaUsertypeMemberKind>>();
	}
	const std::vector<std::vector<uint32_t>>& GetUserTypeFieldArgumentTypeIds(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeFieldArgumentTypeIds_.size())
		{
			return userTypeFieldArgumentTypeIds_[idx.value];
		}
		return Null<std::vector<std::vector<uint32_t>>>();
	}
	const std::vector<uint32_t>& GetUserTypeFieldResultTypeIds(DataIndex idx) const
	{
		if (idx.IsValid() && idx.value < userTypeFieldResultTypeIds_.size())
		{
			return userTypeFieldResultTypeIds_[idx.value];
		}
		return Null<std::vector<uint32_t>>();
	}

	template <auto...ptrs> requires (sizeof...(ptrs) > 0)
	auto operator()(DataIndex idx) const
	{
		return std::tie((this->*ptrs)(idx)...);
	}

	void Commit()
	{
		userTypeNameToDataIndex_.clear();
		userTypeIdToDataIndex_.clear();

		assert(userTypeNames_.size() == userTypeIds_.size());

		for (size_t i = 0; i < userTypeNames_.size(); ++i)
		{
			[[maybe_unused]] auto [_1, nameInserted] =
				userTypeNameToDataIndex_.try_emplace(userTypeNames_[i], i);
			assert(nameInserted);

			[[maybe_unused]] auto [_2, typeIdInserted] =
				userTypeIdToDataIndex_.try_emplace(userTypeIds_[i], i);
			assert(typeIdInserted);
		}

		committed_ = true;
	}

	template <typename T, typename...Args>
		requires (std::same_as<raw_type_t<T>, T> && 
				 (std::is_class_v<T> || std::is_enum_v<T>))
	void ParseUserTypeArgs(std::string_view name, const Args&...args)
	{
		committed_ = false;

		AddEntry();

		userTypeNames_.back() = std::string{ name };
		userTypeIds_.back() = TypeInfo<T>::hash32;

		auto& fieldNames = userTypeFieldNames_.back();
		auto& memberKinds = userTypeFieldMemberKinds_.back();
		auto& argTypeIds = userTypeFieldArgumentTypeIds_.back();
		auto& resultTypeIds = userTypeFieldResultTypeIds_.back();

		detail::parse_lua_usertype_members<T, Args...>::call(
			fieldNames, memberKinds, argTypeIds, resultTypeIds, args...);
	}

	Result<DataIndex> RegisterEntryPacket(EntryPacket&& packet)
	{
		std::string errMsg;
		if (!ValidatePacket(packet, errMsg))
		{
			return MAKE_ERROR(errMsg);
		}
		
		return RegisterEntryPacketImpl(std::move(packet));
	}

	void RegisterEntryPackets(std::vector<EntryPacket>&& packets, std::vector<Error>& errors)
	{
		std::string errMsg{};

		for (size_t i = 0; i < packets.size(); ++i)
		{
			if (!ValidatePacket(packets[i], errMsg))
			{
				errors.emplace_back(MAKE_ERROR(std::move(errMsg)));
				errMsg.clear();

				continue;
			}

			for (size_t j = i + 1; j < packets.size(); ++j)
			{
				if (packets[i].userTypeName == packets[j].userTypeName)
				{
					errMsg = std::format("Duplicate user type name '{}'", packets[i].userTypeName);
					break;
				}
				if (packets[i].userTypeId == packets[j].userTypeId)
				{
					errMsg = std::format("Duplicate type ID for user type name '{}'", packets[i].userTypeName);
					break;
				}
			}

			if (!errMsg.empty())
			{
				errors.emplace_back(MAKE_ERROR(std::move(errMsg)));
				errMsg.clear();

				continue;
			}

			RegisterEntryPacketImpl(std::move(packets[i]));
		}

		if (!IsCommitted())
		{
			Commit();
		}
	}

	bool IsCommitted() const { return committed_; }

private:
	size_t AddEntry()
	{
		const size_t idx = userTypeNames_.size();

		userTypeNames_.emplace_back();
		userTypeIds_.emplace_back();
		userTypeFieldNames_.emplace_back();
		userTypeFieldMemberKinds_.emplace_back();
		userTypeFieldArgumentTypeIds_.emplace_back();
		userTypeFieldResultTypeIds_.emplace_back();

		return idx;
	}

	bool ValidatePacket(const EntryPacket& packet, std::string& errMsgOut) const
	{
		auto err = [&errMsgOut](std::string_view msg) {
			errMsgOut = msg;
			return false;
		};

		if (packet.userTypeName.empty())
		{
			return err("User type name was empty");
		}
		if (packet.userTypeId == kInvalidLuaTypeId)
		{
			return err(std::format("Type ID for user type '{}' was invalid", packet.userTypeName));
		}
		if (packet.fieldNames.size() != packet.fieldMemberKinds.size() ||
			packet.fieldNames.size() != packet.fieldArgumentTypes.size() ||
			packet.fieldNames.size() != packet.fieldResultTypes.size())
		{
			return err(std::format("Inconsistent field data count for user type '{}'", packet.userTypeName));
		}
		if (userTypeNameToDataIndex_.contains(packet.userTypeName))
		{
			return err(std::format("User type name '{}' already registered", packet.userTypeName));
		}
		if (userTypeIdToDataIndex_.contains(packet.userTypeId))
		{
			return err(std::format("Type ID for user type name '{}' already registered", packet.userTypeName));
		}

		return true;
		/*return !packet.userTypeName.empty() &&
			    packet.userTypeId != kInvalidLuaTypeId &&
			    packet.fieldNames.size() == packet.fieldMemberKinds.size() &&
			    packet.fieldNames.size() == packet.fieldArgumentTypes.size() &&
			    packet.fieldNames.size() == packet.fieldResultTypes.size() &&
			   !userTypeNameToDataIndex_.contains(packet.userTypeName) &&
			   !userTypeIdToDataIndex_.contains(packet.userTypeId);*/
	}

	DataIndex RegisterEntryPacketImpl(EntryPacket&& packet)
	{
		committed_ = false;

		const size_t idx = AddEntry();
		userTypeNames_[idx] = std::move(packet.userTypeName);
		userTypeIds_[idx] = packet.userTypeId;
		userTypeFieldNames_[idx] = std::move(packet.fieldNames);
		userTypeFieldMemberKinds_[idx] = std::move(packet.fieldMemberKinds);
		userTypeFieldArgumentTypeIds_[idx] = std::move(packet.fieldArgumentTypes);
		userTypeFieldResultTypeIds_[idx] = std::move(packet.fieldResultTypes);

		return DataIndex{ idx };
	}

	std::vector<std::string> userTypeNames_;
	std::vector<uint32_t> userTypeIds_;
	std::vector<std::vector<std::string>> userTypeFieldNames_;
	std::vector<std::vector<LuaUsertypeMemberKind>> userTypeFieldMemberKinds_;
	std::vector<std::vector<std::vector<uint32_t>>> userTypeFieldArgumentTypeIds_;
	std::vector<std::vector<uint32_t>> userTypeFieldResultTypeIds_;

	std::unordered_map<std::string_view, size_t> userTypeNameToDataIndex_;
	std::unordered_map<uint32_t, size_t> userTypeIdToDataIndex_;

	bool committed_ = false;
};