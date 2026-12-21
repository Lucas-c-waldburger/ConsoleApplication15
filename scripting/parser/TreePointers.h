#pragma once
#include "TreeCursor.h"
#include <memory>

namespace lua {

using UniqueTSParserPtr = std::unique_ptr < TSParser,
	decltype([](TSParser* p) { ts_parser_delete(p); }) > ;

inline UniqueTSParserPtr CreateUniqueTSParserPtr()
{
	return UniqueTSParserPtr(ts_parser_new());
}

using UniqueTSTreePtr = std::unique_ptr < TSTree,
	decltype([](TSTree* t) { ts_tree_delete(t); }) > ;

inline UniqueTSTreePtr CreateUniqueTSTreePtr(TSParser* parser, const TSTree* oldTree,
	std::string_view src)
{
	const auto size = static_cast<uint32_t>(src.size());
	return UniqueTSTreePtr(ts_parser_parse_string(parser, oldTree, src.data(), size));
}

inline UniqueTSTreePtr CreateUniqueTSTreePtr(TSParser* parser, const TSTree* oldTree,
	TSInput input)
{
	return UniqueTSTreePtr(ts_parser_parse(parser, oldTree, input));
}

} // lua