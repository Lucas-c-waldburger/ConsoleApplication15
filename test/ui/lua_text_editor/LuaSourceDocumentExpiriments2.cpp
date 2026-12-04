#include "LuaSourceDocumentExipiriments2.h"

#if IMGUI_ENABLED
#include <boost/pfr.hpp>
// to parse type hints:
 // look inside ParsedLuaUserTypes
 // then look inside symbol instances for tables with that name

//// TODO: handle..
 // anonymous function calls (instiating scoped globals immeditaely)


namespace ui {

namespace {

static constexpr IndexExprType kDefaultTableIndexExprTypes =
	(IndexExprType::Bracket | IndexExprType::Dot);

IndexExprType GetIndexExprType(std::string_view nodeType)
{
	if (nodeType == NodeName::kDotIndexExpression)
	{
		return IndexExprType::Dot;
	}
	if (nodeType == NodeName::kMethodIndexExpression)
	{
		return IndexExprType::Method;
	}
	if (nodeType == NodeName::kBracketIndexExpression)
	{
		return IndexExprType::Bracket;
	}

	return static_cast<IndexExprType>(0);
}

ScopeKind GetScopeKind(const TreeNode& node)
{
	const auto type = node.GetType();

	if (type == NodeName::kChunk)
	{
		return ScopeKind::Chunk;
	}
	if (type == NodeName::kBlock)
	{
		return ScopeKind::Block;
	}

	return ScopeKind::Function;
}

ScopeClass DecideGlobalScopeClass(const ScopeTree& scopes)
{
	const auto fnScope = scopes.FindEnclosingFunctionScope(scopes.current);

	return fnScope != Null<ScopeID>()
		? ScopeClass::ScopedGlobal
		: ScopeClass::UnscopedGlobal;
}

ScopeClass GetScopeClass(const TreeNode& node, const ScopeTree& scopes)
{
	auto ch = node.GetChild(0);

	if (ch && ch.GetType() == kLocalName)
	{
		return ScopeClass::Local;
	}
	
	return DecideGlobalScopeClass(scopes);
}

bool IsScopeNode(const TreeNode& node)
{
	const auto type = node.GetType();

	return type == NodeName::kChunk ||
		   type == NodeName::kFunctionDeclaration ||
		   type == NodeName::kFunctionDefinition ||
		   type == NodeName::kBlock;
}

size_t GetSymbolVisibilityEnd(ScopeClass scopeClass, const ScopeTree& scopes)
{
	return scopeClass == ScopeClass::UnscopedGlobal
		? scopes.GetDocumentEnd()
		: scopes.GetCurrentScopeEnd();
}

struct ExpressionExamReport
{
	InstanceSuperType super;

};

InstanceSuperType GetInstanceSuperType(TreeCursor& cursor)
{
	InstanceSuperType super = InstanceSuperType::Unresolved;

	const auto type = cursor.CurrentNode().GetType();
	if (type == NodeName::kTableConstructor)
	{
		super = InstanceSuperType::Table;
	}
	else if (type == NodeName::kFunctionDefinition)
	{
		super = InstanceSuperType::Function;
	}
	else if (type == NodeName::kFunctionCall)
	{

	}
	else if (type == NodeName::kNumber ||
			 type == NodeName::kBoolean ||
			 type == NodeName::kString)
	{
		super = InstanceSuperType::Native;
	}

	cursor.GoToParent();

	return super;
}

bool ParseSymbolIdentifiersImpl(TreeCursor& cursor, ParsedIdentifiers& parsedIdentifiers,
								std::vector<SourceDocumentError>& errors)
{
	auto node = cursor.CurrentNode();
	if (node.GetType() == NodeName::kIdentifier)
	{
		parsedIdentifiers.text.emplace_back(node.GetText());

		return true;
	}
	else if (IsIndexExpressionNode(node))
	{
		parsedIdentifiers.text.emplace_back(GetIndexExprType(node.GetType()));

		if (!cursor.GoToFirstChild())
		{
			errors.emplace_back(node.GetSourceLocation(), 
				"Failed to go to first child of index expression node");
			return false;
		}

		if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, errors))
		{
			cursor.GoToParent();
			return false;
		}

		if (!cursor.GoToNextNamedSibling())
		{
			errors.emplace_back(cursor.CurrentNode().GetSourceLocation(), 
				"Failed to go to next sibling of index expression node");

			cursor.GoToParent();
			return false;
		}

		node = cursor.CurrentNode();
		if (node.GetType() != NodeName::kIdentifier)
		{
			errors.emplace_back(node.GetSourceLocation(), 
				std::format("Expected next sibling of index "
				"expression node to be identifier, got '{}'", node.GetType()));

			cursor.GoToParent();
			return false;
		}

		parsedIdentifiers.text.emplace_back(node.GetText());

		cursor.GoToParent();

		return true;
	}
	else if (node.GetType() == NodeName::kFunctionCall)
	{
		if (!cursor.GoToFirstChild())
		{
			errors.emplace_back(node.GetSourceLocation(), 
				"Failed to go to first child of function_call node");
			return false;
		}

		const bool success =
			ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, errors);

		cursor.GoToParent();

		return success;
	}

	return false;
}

ParsedIdentifiers ParseSymbolIdentifiers(TreeCursor& cursor, 
										 std::vector<SourceDocumentError>& errors)
{
	assert(cursor.CurrentNode().GetType() == NodeName::kVariableList);

	ParsedIdentifiers parsedIdentifiers;

	if (!ParseSymbolIdentifiersImpl(cursor, parsedIdentifiers, errors))
	{
		parsedIdentifiers.text.clear();
		parsedIdentifiers.indexTypes.clear();
	}
}

std::pair<std::string_view, TypeHint> 
ParseTypedIdentifier(TreeCursor& cursor, std::vector<SourceDocumentError>& errors)
{
	assert(cursor.CurrentNode().GetType() == NodeName::kTypedIdentifier);

	std::pair<std::string_view, TypeHint> result;

	if (!cursor.GoToFirstChild())
	{
		errors.emplace_back(cursor.CurrentNode().GetSourceLocation(),
			"Failed to go to first child of typed_identifier node");

		return result;
	}

	auto node = cursor.CurrentNode();
	if (node.GetType() != NodeName::kIdentifier)
	{
		errors.emplace_back(node.GetSourceLocation(),
			std::format("Expected first child of typed_identifier node "
			"to be identifier, got '{}'", node.GetType()));

		return result;
	}

	auto ident = node.GetText();
	if (ident.empty())
	{
		errors.emplace_back(node.GetSourceLocation(), "Identifier node text was empty");

		return result;
	}

	result.first = ident;

	if (!cursor.GoToNextSibling())
	{
		return result;
	}

	node = cursor.CurrentNode();
	if (node.GetType() != ":")
	{
		errors.emplace_back(node.GetSourceLocation(),
			std::format("Expected ':' node after identifier, got {}", node.GetType()));

		cursor.GoToParent();
		return result;
	}

	result.second.span.start = node.GetStartPos();
	result.second.span.end = node.GetStartPos();

	if (!cursor.GoToNextSibling())
	{
		errors.emplace_back(node.GetSourceLocation(), 
			"failed to go to next sibling after ':' node");

		cursor.GoToParent();
		return result;
	}

	node = cursor.CurrentNode();
	result.second.span.end = node.GetEndPos();

	if (node.GetType() != NodeName::kIdentifier)
	{
		errors.emplace_back(node.GetSourceLocation(),
			std::format("Expected second child of typed_identifier node "
			"to be identifier, got '{}'", node.GetType()));

		cursor.GoToParent();
		return result;
	}

	auto typeText = node.GetText();
	if (typeText.empty())
	{
		errors.emplace_back(node.GetSourceLocation(), "identifier text was empty");
	}
	else
	{
		result.second.text = typeText;
	}

	cursor.GoToParent();
}

TreeCursor GetInnerExpressionListCursor(TreeCursor& cursor, 
									    std::vector<SourceDocumentError>& errors)
{
	auto node = cursor.CurrentNode();
	assert(node.GetType() == NodeName::kExpressionList);

	if (node.GetNamedChildCount() != 1)
	{
		errors.emplace_back(node.GetSourceLocation(),
			"expression_list node did not have one named child");

		return {};
	}

	if (!cursor.GoToFirstNamedChild())
	{
		errors.emplace_back(node.GetSourceLocation(),
			"failed to go to first named child of expression_list node");

		return {};
	}

	auto branched = cursor.Branch();

	cursor.GoToParent();

	return branched;
}

//void EvaluateFunctionCall(TreeCursor& cursor, SymbolParseContext& ctx)
//{
//	assert(cursor.CurrentNode().GetType() == NodeName::kFunctionCall);
//
//	if (!cursor.GoToFirstChild())
//	{
//		ctx.AddError(cursor, "Failed to go to first child of function_call node");
//
//		return;
//	}
//
//	size_t depth = 1;
//
//	auto node = cursor.CurrentNode();
//	if (node.GetType() == NodeName::kParenthesizedExpression)
//	{
//		// anonymous fn call
//		if (!cursor.GoToFirstChild())
//		{
//			ctx.AddError(cursor, "Failed to go to first child of parenthesized_expression node");
//
//			cursor.GoToParent(depth);
//			return;
//		}
//		++depth;
//
//		node = cursor.CurrentNode();
//		if (node.GetType() != NodeName::kFunctionDefinition)
//		{
//			ctx.AddError(node, std::format("Expected function_definition node, got {}",
//				node.GetType()));
//
//			cursor.GoToParent(depth);
//			return;
//		}
//
//		ctx.scopes.PushScope(node);
//
//		// eval - all globals start unscoped
//
//		ctx.scopes.PopScope();
//	}
//	else
//	{
//		const auto idents = ParseSymbolIdentifiers(cursor, ctx.errors);
//		if (!idents)
//		{
//			cursor.GoToParent(depth);
//			return;
//		}
//
//		const auto symKey = ctx.symbols.FindNearestVisibleSymbol(
//			idents, node.GetSourceLocation());
//		if (!symKey)
//		{
//			cursor.GoToParent(depth);
//			return;
//		}
//
//		assert(symKey.instanceId < ctx.symbols.instances.Size());
//
//		const auto [instScopeId, instSuper] = 
//			ctx.symbols.instances.GetView<&SymbolInstance::scopeId, 
//										  &SymbolInstance::super>(symKey.instanceId);
//
//		if (instSuper != InstanceSuperType::Function)
//		{
//			cursor.GoToParent(depth);
//			return;
//		}
//
//		assert(instScopeId < ctx.scopes.Size());
//
//		for (size_t i = 0; i < ctx.symbols.instances.Size())
//	}
//
//}

bool ParseVariableDeclaration(TreeCursor& cursor, SymbolParseContext& ctx)
{
	auto node = cursor.CurrentNode();
	assert(node.GetType() == NodeName::kVariableDeclaration);

	size_t symVisStart = node.GetEndPos();

	if (!cursor.GoToFirstChild())
	{
		ctx.AddError(node, "Failed to go to first child of variable_declaration node");
		return false;
	}

	size_t depth = 1;

	const auto scopeClass = GetScopeClass(cursor.CurrentNode(), ctx.scopes);

	if (!cursor.GoToNextSibling())
	{
		ctx.AddError(cursor, "Failed to go to node after local/global");

		cursor.GoToParent();
		return false;
	}

	node = cursor.CurrentNode();

	SymbolInstance symInst{
		.location = node.GetSourceLocation(),
		.visibility = { symVisStart, GetSymbolVisibilityEnd(scopeClass, ctx.scopes) },
		.activity = InstanceActivity::Declaration,
		.scopeId = ctx.scopes.current,
		.scopeClass = scopeClass
	};

	bool hasAssignStmt = false;

	if (node.GetType() == NodeName::kAssignmentStatement)
	{
		// move cursor to inner variable_list
		hasAssignStmt = true;

		if (node.GetNamedChildCount() != 2)
		{
			ctx.AddError(cursor,
				"assignment_statement node did not have two named children");

			cursor.GoToParent(depth);
			return false;
		}

		if (!cursor.GoToFirstChild())
		{
			ctx.AddError(cursor,
				"failed to go to first child of assignment_statement node");

			cursor.GoToParent(depth);
			return false;
		}
		++depth;
	}

	node = cursor.CurrentNode();
	if (node.GetType() != NodeName::kVariableList)
	{
		ctx.AddError(node, std::format("Expected variable_list node, got '{}'", node.GetType()));

		cursor.GoToParent(depth);
		return false;
	}

	if (node.GetChildCount() != 1)
	{
		ctx.AddError(node, "variable_list node did not have one child");

		cursor.GoToParent(depth);
		return false;
	}

	if (!cursor.GoToFirstChild())
	{
		ctx.AddError(cursor, "failed to go to first child of variable_list node");

		cursor.GoToParent(depth);
		return false;
	}
	++depth;

	if (cursor.CurrentNode().GetType() != NodeName::kTypedIdentifier)
	{
		ctx.AddError(cursor, "first child of variable_list node was not typed_identifier");

		cursor.GoToParent(depth);
		return false;
	}

	auto [ident, typeHint] = ParseTypedIdentifier(cursor, ctx.errors);
	if (ident.empty())
	{
		cursor.GoToParent(depth);
		return false;
	}

	const auto newInstId = ctx.AddSymbolInstance(std::move(symInst));

	const auto newSymId = ctx.symbols.tree.AddEntry();
	ctx.symbols.tree.identifiers[newSymId] = ident;
	ctx.symbols.tree.nodes[newSymId].instances.emplace_back(newInstId);

	typeHint.instanceId = newInstId;
	ctx.typeHints.PushBack(std::move(typeHint));
	
	if (!hasAssignStmt)
	{
		cursor.GoToParent(depth);
		return true;
	}

	cursor.GoToParent(2); // back to variable_list
	----depth;

	if (!cursor.GoToNextNamedSibling()) // to expression_list
	{
		ctx.AddError(cursor, "failed to go to expression_list node after variable_list");

		cursor.GoToParent(depth);
		return true;
	}

	node = cursor.CurrentNode();
	if (node.GetType() != NodeName::kExpressionList)
	{
		ctx.AddError(node, std::format("Expected expression_list node, got {}", 
			node.GetType()));

		return true;
	}

	if (auto branch = GetInnerExpressionListCursor(cursor, ctx.errors))
	{
		const auto super = GetInstanceSuperType(branch);

		ctx.symbols.instances.GetView<&SymbolInstance::super>(newInstId) = super;
			
		assert(newInstId < ctx.instanceCursors.size());
		ctx.instanceCursors[newInstId] = std::move(branch);

		if (super == InstanceSuperType::Table)
		{
			ParseTable(ctx.instanceCursors[newInstId], newSymId, ctx);
		}
	}

	cursor.GoToParent(depth);

	return true;
}

bool ParseTable(TreeCursor& cursor, SymbolID tblSymId, SymbolParseContext& ctx)
{
	// pull out shared data from the table declaration instance
	assert(tblSymId < ctx.symbols.tree.Size());
	auto& tblSym = ctx.symbols.tree.nodes[tblSymId];

	assert(tblSym.instances.size() == 1);
	const auto tblInstId = tblSym.instances[0]; // table decl instance

	assert(tblInstId < ctx.symbols.instances.Size());
	const auto [tblInstVis, tblInstScopeId, tblInstScopeClass] = 
		ctx.symbols.instances.GetView<&SymbolInstance::visibility, &SymbolInstance::scopeId,
									  &SymbolInstance::scopeClass>(tblInstId);

	// get to table fields
	auto node = cursor.CurrentNode();
	assert(node.GetType() == NodeName::kTableConstructor);

	if (!cursor.GoToFirstChild())
	{
		ctx.AddError(node, "Failed to go to first child of table_constructor node");

		cursor.GoToParent();
		return false;
	}
	
	// go through table fields, add symbols for members
	do
	{
		node = cursor.CurrentNode();
		if (node.GetType() != NodeName::kField)
		{
			ctx.AddError(node, std::format("Expected child of "
				"table_constructor node to be field, got '{}'", node.GetType()));
			continue;
		}

		const auto fieldLoc = node.GetSourceLocation();

		if (!cursor.GoToFirstChild())
		{
			ctx.AddError(node, "Failed to go to first child of field node");
			continue;
		}

		node = cursor.CurrentNode();
		if (node.GetType() != NodeName::kIdentifier)
		{
			ctx.AddError(node, "Non-identifier table keys are not currently supported");

			cursor.GoToParent();
			continue;
		}

		const auto ident = node.GetText();
		if (ident.empty())
		{
			ctx.AddError(node, "Identifier node text was empty");

			cursor.GoToParent();
			continue;
		}

		const auto fieldInstId = ctx.symbols.instances.PushBack({
			.location = node.GetSourceLocation(),
			.visibility = tblInstVis,
			.activity = InstanceActivity::Declaration,
			.scopeId = tblInstScopeId,
			.scopeClass = tblInstScopeClass
		});

		const auto fieldSymId = ctx.symbols.tree.AddEntry();
		ctx.symbols.tree.identifiers[fieldSymId] = ident;
		ctx.symbols.tree.indexTypes[fieldSymId] = kDefaultTableIndexExprTypes;
		ctx.symbols.tree.nodes[fieldSymId].instances.emplace_back(fieldInstId);

		tblSym.children.emplace_back(fieldSymId);

		if (!cursor.GoToNextSibling())
		{
			ctx.AddError(cursor, "Failed to go to next sibling of after identifier node");

			cursor.GoToParent();
			continue;
		}

		if (auto branch = cursor.Branch())
		{
			const auto super = GetInstanceSuperType(branch);

			ctx.symbols.instances.GetView<&SymbolInstance::super>(fieldInstId) = super;

			assert(fieldInstId < ctx.instanceCursors.size());
			ctx.instanceCursors[fieldInstId] = std::move(branch);

			if (super == InstanceSuperType::Table)
			{
				ParseTable(ctx.instanceCursors[fieldInstId], fieldSymId, ctx);
			}
			else if (super == InstanceSuperType::Function)
			{
				ctx.symbols.tree.indexTypes[fieldSymId] |= IndexExprType::Method;
			}
		}

		// Add more key representations later
		cursor.GoToParent();

	} while (cursor.GoToNextNamedSibling());

	cursor.GoToParent();

	return true;
}

bool ParseAssignmentStatement(TreeCursor& cursor, SymbolParseContext& ctx)
{
	auto node = cursor.CurrentNode();
	assert(node.GetType() == NodeName::kAssignmentStatement);

	const auto assignLoc = node.GetSourceLocation();
	size_t symVisStart = node.GetEndPos();

	if (!cursor.GoToFirstChild())
	{
		ctx.AddError(node, "Failed to go to first child of assignment_statement node");

		return false;
	}

	size_t depth = 1;

	node = cursor.CurrentNode();
	if (node.GetType() != NodeName::kVariableList)
	{
		ctx.AddError(node, std::format("Expected first child of "
			"assignement_statement node to be variable_list, got '{}'", node.GetType()));

		cursor.GoToParent(depth);
		return false;
	}

	auto symIdentifiers = ParseSymbolIdentifiers(cursor, ctx.errors);
	if (!symIdentifiers)
	{
		cursor.GoToParent(depth);
		return false;
	}

	SymbolInstance newSymInst{
		.location = assignLoc,
		.scopeId = ctx.scopes.current
	};

	const auto prevSym = ctx.symbols.FindNearestVisibleSymbol(
		symIdentifiers, assignLoc);

	auto scopeClass = (!prevSym)
		? DecideGlobalScopeClass(ctx.scopes)
		: ctx.symbols.instances.GetView<&SymbolInstance::scopeClass>(prevSym.instanceId);

	newSymInst.activity = (!prevSym)
		? InstanceActivity::Declaration
		: InstanceActivity::Assignment;

	newSymInst.visibility = {
		symVisStart, GetSymbolVisibilityEnd(scopeClass, ctx.scopes)
	};

	const auto newInstId = ctx.AddSymbolInstance(std::move(newSymInst));
	const auto owningSymId = prevSym == Null<SymbolID>()
		? ctx.symbols.tree.AddEntry()
		: prevSym.symbolId;

	ctx.symbols.tree.identifiers[owningSymId] = symIdentifiers.text.back();
	ctx.symbols.tree.nodes[owningSymId].instances.emplace_back(newInstId);

	if (!cursor.GoToNextNamedSibling())
	{
		ctx.AddError(cursor, "Failed to go to next sibling of assignment_statement node");

		cursor.GoToParent(depth);
		return true;
	}

	node = cursor.CurrentNode();
	if (node.GetType() != NodeName::kExpressionList)
	{
		ctx.AddError(node, std::format("Expected expression_list node, got {}",
			node.GetType()));

		cursor.GoToParent(depth);
		return true;
	}

	if (auto branch = GetInnerExpressionListCursor(cursor, ctx.errors))
	{
		const auto super = GetInstanceSuperType(branch);

		ctx.symbols.instances.GetView<&SymbolInstance::super>(newInstId) = super;

		assert(newInstId < ctx.instanceCursors.size());
		ctx.instanceCursors[newInstId] = std::move(branch);

		if (super == InstanceSuperType::Table)
		{
			//ParseTable(ctx.instanceCursors[newInstId], parentSymId, ctx);
		}
		else if (super == InstanceSuperType::Function)
		{
			//const auto& symNode = ctx.symbols.tree.nodes[owningSymId];
			//if (symNode.parent < ctx.symbols.tree.Size() &&
			//	ctx.symbols.tree.)
			//{
			//	
			//}

			//ctx.symbols.tree.nodes[parentSymId].instances.back
		}
	}
	
}

} // unnamed


void ui::ScopeTree::PushScope(const TreeNode& node, InstanceID curInstanceId)
{
	const size_t idx = Size();
	if (idx > 0)
	{
		assert(current < nodes.size());
		nodes[current].children.emplace_back(idx);
	}

	kinds.emplace_back(GetScopeKind(node));
	locations.emplace_back(node.GetSourceLocation());
	instanceStarts.emplace_back(curInstanceId);
	resultTypeIds.emplace_back(kUnresolvedLuaTypeId);
	flags.emplace_back(0);

	auto& newScope = nodes.emplace_back();
	newScope.index = idx;
	newScope.parent = idx > 0 ? current : Null<size_t>();

	current = idx;
}

bool ScopeTree::PopScope()
{
	if (current < nodes.size() && nodes[current].parent < nodes.size())
	{
		current = nodes[current].parent;
		return true;
	}
	return false;
}

bool ScopeTree::NodeEndsCurrentScope(const TreeNode& node) const
{
	return current > 0 &&
		   current < Size() &&
		   node.GetStartPos() > locations[current].end;
}

ScopeID ScopeTree::FindEnclosingFunctionScope(ScopeID scopeId) const
{
	while (scopeId < Size())
	{
		if (kinds[scopeId] == ScopeKind::Function)
		{
			break;
		}

		scopeId = nodes[scopeId].parent;
	}

	return scopeId;
}

size_t ScopeTree::GetCurrentScopeEnd() const
{
	return (current < Size()) ? locations[current].end : Null<size_t>();
}

size_t ScopeTree::Size() const
{
	const size_t sz = kinds.size();

	assert(sz == locations.size());
	assert(sz == nodes.size());
	assert(sz == flags.size());

	return sz;
}

size_t ScopeTree::GetDocumentEnd() const
{
	return (locations.size() > 0) ? locations[0].end : Null<size_t>();
}

size_t SymbolTree::Size()
{
	const auto sz = identifiers.size();

	assert(sz == indexTypes.size());
	assert(sz == nodes.size());

	return sz;
}

SymbolID SymbolTree::AddEntry()
{
	const auto id = Size();

	identifiers.emplace_back();
	indexTypes.emplace_back(0);
	nodes.emplace_back();

	return id;
}

void SymbolParseContext::InsertInstancesAndUpdateIDs(std::vector<SymbolInstance>&& newInstances, 
													 std::vector<TreeCursor>&& cursors,
													 size_t pos)
{
	assert(newInstances.size() == cursors.size());
	assert(pos <= symbols.instances.Size());
	const size_t amount = newInstances.size();

	for (auto& symNode : symbols.tree.nodes)
	{
		for (auto& inst : symNode.instances)
		{
			if (inst >= pos)
			{
				inst += amount;
			}
		}

		for (const auto& newInst : newInstances)
		{
			
		}
	}

	symbols.instances.Insert(std::move(newInstances), pos);
	instanceCursors.insert(instanceCursors.begin() + pos, 
		std::make_move_iterator(cursors.begin()),
		std::make_move_iterator(cursors.end()));

	for (auto& instStart : scopes.instanceStarts)
	{
		if (instStart >= pos)
		{
			instStart += amount;
		}
	}

	for (size_t i = pos + amount; i < symbols.instances.Size(); ++i)
	{

	}
}

void SymbolParseContext::AddError(const TreeNode& node, std::string_view msg)
{
	errors.emplace_back(std::string{ msg }, node.GetSourceLocation());
}

void SymbolParseContext::AddError(const TreeCursor& cursor, std::string_view msg)
{
	AddError(cursor.CurrentNode(), msg);
}

InstanceID SymbolParseContext::AddSymbolInstance(SymbolInstance&& inst)
{
	const auto id = symbols.instances.PushBack(std::move(inst));
	instanceCursors.emplace_back();

	return id;
}

bool Symbols::MakeInstanceGap(size_t start, size_t len)
{
	
}

SymbolKey Symbols::FindNearestVisibleSymbol(const ParsedIdentifiers& idents,
											SourceLocation loc) const
{
	if (idents.text.empty())
	{
		return {};
	}

	assert(idents.indexTypes.size() == idents.text.size() - 1);

	size_t startIdentIdx = idents.text.size() - 1;

	for (size_t i = tree.identifiers.size(); i-- > 0;)
	{
		auto currNodeId = i;
		auto currIdentIdx = startIdentIdx;
		bool found = false;

		while (currNodeId < tree.nodes.size())
		{
			if (tree.identifiers[currNodeId] != idents.text[currIdentIdx])
			{
				break;
			}

			const auto& currNode = tree.nodes[currNodeId];

			if (currIdentIdx == 0) // root ident
			{
				if (currNode.parent == Null<SymbolID>())
				{
					// possibly right symbol, same name and valid chain up
					found = true;
				}

				break;
			}

			if ((idents.indexTypes[currIdentIdx - 1] & tree.indexTypes[currNodeId]) == 0)
			{
				// not the right symbol, couldn't have indexed into this properly
				break;
			}

			currNodeId = currNode.parent;
			--currIdentIdx;
		}

		if (!found)
		{
			continue;
		}

		const auto& foundNode = tree.nodes[i];
		assert(!foundNode.instances.empty());

		for (size_t j = foundNode.instances.size(); j-- > 0;)
		{
			const auto instId = foundNode.instances[j];
			assert(instId < instances.Size());

			auto instVis = instances.GetView<&SymbolInstance::visibility>(instId);
			if (loc.Inside(instVis))
			{
				return { i, instId };
			}
		}

		// not the right symbol, no instances visible
	}

	return {};
}

} // ui

#endif