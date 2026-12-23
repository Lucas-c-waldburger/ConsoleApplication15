//#include "TreeFieldIDReference.h"
//
//#if IMGUI_ENABLED
//#include <boost/pfr.hpp>
//
//namespace ui {
//
//const FieldIDReference FieldIDReference::Create(const TSLanguage* lang)
//{
//	assert(lang);
//
//	FieldIDReference ref{};
//
//	static constexpr auto kFieldNames = boost::pfr::names_as_array<FieldIDReference>();
//	static constexpr auto kFieldKeys = [] {
//		std::array<std::string_view, kFieldNames.size()> result;
//		for (size_t i = 0; i < kFieldNames.size(); ++i)
//		{
//			result[i] = kFieldNames[i].substr(0, kFieldNames[i].size() - 1);
//		}
//		return result;
//	}();
//
//	boost::pfr::for_each_field(ref, [lang](auto&& field, size_t i) {
//		field = ts_language_field_id_for_name(lang, kFieldKeys[i].data(), 
//													kFieldKeys[i].size());
//	});
//
//	return ref;
//}
//
//} // ui
//
//#endif