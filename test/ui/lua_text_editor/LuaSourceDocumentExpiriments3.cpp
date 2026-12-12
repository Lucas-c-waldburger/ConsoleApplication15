#include "LuaSourceDocumentExpiriments3.h"
#include "LuaSourceDocumentExpiriments3.h"
#if IMGUI_ENABLED
#include "../../scripting/LuaNativeTypeIdUtils.h"
#include <algorithm>
#include <functional>
#include <limits>

namespace ui {
namespace {
using Document = LuaSourceDocumentExpiriments3;
using Type = Document::Type;
using Kind = Document::TypeKind;

Type MakeNative(uint32_t id, Kind kind, std::string_view name = {}) { return { kind, id, name }; }

bool IsExpressionNode(std::string_view type)
{
    return type == NodeName::kIdentifier || IsIndexExpressionNodeType(type) ||
           type == NodeName::kFunctionCall || type == NodeName::kNumber ||
           type == NodeName::kString || type == NodeName::kTrue ||
           type == NodeName::kFalse || type == NodeName::kNil;
}

IndexExpressionType GetIndexExpressionType(const TreeNode& node)
{
    if (node.GetType() == NodeName::kDotIndexExpression) return IndexExpressionType::Dot;
    if (node.GetType() == NodeName::kMethodIndexExpression) return IndexExpressionType::Method;
    if (node.GetType() == NodeName::kBracketIndexExpression) return IndexExpressionType::Bracket;
    return IndexExpressionType::None;
}

void ParseChainNode(const TreeNode& node, Document::Chain& chain)
{
    const auto type = node.GetType();
    if (type == NodeName::kIdentifier)
    {
        if (chain.rootName.empty())
        {
            chain.rootName = node.GetText();
            chain.rootLocation = node.GetSourceLocation();
        }
        return;
    }
    if (IsIndexExpressionNodeType(type))
    {
        if (node.GetNamedChildCount() < 2) return;
        ParseChainNode(node.GetNamedChild(0), chain);
        const auto rhs = node.GetNamedChild(1);
        Document::Member member;
        member.name = rhs.GetText();
        member.location = rhs.GetSourceLocation();
        member.access = GetIndexExpressionType(node);
        chain.members.emplace_back(member);
        return;
    }
    if (type == NodeName::kFunctionCall)
    {
        if (node.GetNamedChildCount() == 0) return;
        ParseChainNode(node.GetNamedChild(0), chain);
        if (!chain.members.empty()) chain.members.back().invoked = true;
        else if (!chain.rootName.empty()) chain.rootLocation = node.GetNamedChild(0).GetSourceLocation();
        return;
    }
    if (type == NodeName::kParenthesizedExpression && node.GetNamedChildCount() != 0)
        ParseChainNode(node.GetNamedChild(0), chain);
}

void FindTypedIdentifiers(const TreeNode& node, size_t scope, std::vector<Document::Declaration>& out)
{
    if (node.GetType() == NodeName::kTypedIdentifier && node.GetNamedChildCount() > 0)
    {
        auto name = node.GetNamedChild(0);
        if (name.GetType() == NodeName::kIdentifier)
        {
            Document::Declaration declaration;
            declaration.name = name.GetText();
            declaration.location = name.GetSourceLocation();
            declaration.scope = scope;
            if (node.GetNamedChildCount() > 1)
            {
                auto type = node.GetNamedChild(node.GetNamedChildCount() - 1);
                if (type.GetType() == NodeName::kIdentifier && !(type.GetSourceLocation() == name.GetSourceLocation()))
                {
                    declaration.typeName = type.GetText();
                    declaration.typeLocation = type.GetSourceLocation();
                }
            }
            out.emplace_back(declaration);
        }
        return;
    }
    for (size_t i = 0; i < node.GetNamedChildCount(); ++i)
        FindTypedIdentifiers(node.GetNamedChild(i), scope, out);
}
}

LuaSourceDocumentExpiriments3 LuaSourceDocumentExpiriments3::Parse(
    TreeCursor& rootCursor, const ParsedLuaUserTypeInfo& userTypeInfo)
{
    LuaSourceDocumentExpiriments3 result;
    result.source_ = rootCursor.source;
    result.userTypeInfo_ = &userTypeInfo;
    result.scopes_.push_back({ { 0, result.source_.size() }, std::numeric_limits<size_t>::max() });
    result.CollectNode(rootCursor.CurrentNode(), 0);
    result.Resolve();
    return result;
}

void LuaSourceDocumentExpiriments3::CollectNode(const TreeNode& node, size_t scope)
{
    if (!node) return;
    if (node.GetType() == NodeName::kVariableDeclaration || node.GetType() == NodeName::kParameters)
        CollectDeclaration(node, scope);

    size_t childScope = scope;
    if (node.GetType() == NodeName::kBlock || node.GetType() == NodeName::kChunk)
    {
        if (node.GetStartPos() != scopes_[scope].location.start || scope != 0)
        {
            childScope = scopes_.size();
            scopes_.push_back({ node.GetSourceLocation(), scope });
        }
    }

    if (IsExpressionNode(node.GetType())) CollectChains(node);
    for (size_t i = 0; i < node.GetNamedChildCount(); ++i)
        CollectNode(node.GetNamedChild(i), childScope);
}

void LuaSourceDocumentExpiriments3::CollectDeclaration(const TreeNode& node, size_t scope)
{
    FindTypedIdentifiers(node, scope, declarations_);

    TreeNode variableList;
    TreeNode expressionList;
    std::function<void(const TreeNode&)> findLists = [&](const TreeNode& current) {
        if (!current) return;
        if (current.GetType() == NodeName::kVariableList && !variableList) variableList = current;
        if (current.GetType() == NodeName::kExpressionList && !expressionList) expressionList = current;
        for (size_t i = 0; i < current.GetNamedChildCount(); ++i) findLists(current.GetNamedChild(i));
    };
    findLists(node);

    for (size_t i = 0; variableList && i < variableList.GetNamedChildCount(); ++i)
    {
        const auto identifier = variableList.GetNamedChild(i);
        const auto name = identifier.GetType() == NodeName::kTypedIdentifier
            ? identifier.GetNamedChild(0) : identifier;
        if (name.GetType() != NodeName::kIdentifier) continue;

        const bool alreadyDeclared = std::any_of(declarations_.begin(), declarations_.end(),
            [&](const Declaration& declaration) {
                return declaration.scope == scope && declaration.location == name.GetSourceLocation();
            });
        if (alreadyDeclared) continue;

        Declaration declaration;
        declaration.name = name.GetText();
        declaration.location = name.GetSourceLocation();
        declaration.scope = scope;
        if (expressionList && i < expressionList.GetNamedChildCount())
        {
            const auto expression = expressionList.GetNamedChild(i);
            const auto type = expression.GetType();
            if (type == NodeName::kNumber) declaration.type = { Kind::Number, kNativeNumberLuaTypeId, "number" };
            else if (type == NodeName::kString) declaration.type = { Kind::String, kNativeStringLuaTypeId, "string" };
            else if (type == NodeName::kTrue || type == NodeName::kFalse) declaration.type = { Kind::Boolean, kNativeBooleanLuaTypeId, "boolean" };
            else if (type == NodeName::kNil) declaration.type = { Kind::Nil, kNilLuaTypeId, "nil" };
        }
        declarations_.emplace_back(declaration);
    }
}

void LuaSourceDocumentExpiriments3::CollectChains(const TreeNode& node)
{
    Chain chain;
    chain.location = node.GetSourceLocation();
    ParseChainNode(node, chain);
    if (!chain.rootName.empty() && (chain.members.size() != 0 || node.GetType() == NodeName::kIdentifier))
        chains_.emplace_back(std::move(chain));
}

Type LuaSourceDocumentExpiriments3::ResolveTypeName(std::string_view name) const
{
    if (name.empty()) return {};
    if (name == "nil") return MakeNative(kNilLuaTypeId, Kind::Nil, name);
    if (name == "number") return MakeNative(kNativeNumberLuaTypeId, Kind::Number, name);
    if (name == "string") return MakeNative(kNativeStringLuaTypeId, Kind::String, name);
    if (name == "boolean") return MakeNative(kNativeBooleanLuaTypeId, Kind::Boolean, name);
    if (name == "function") return MakeNative(kNativeFunctionLuaTypeId, Kind::Function, name);
    if (userTypeInfo_)
    {
        auto index = userTypeInfo_->GetDataIndex(name);
        if (index.IsValid()) return { Kind::UserType, userTypeInfo_->GetUserTypeId(index), name };
    }
    return { Kind::Invalid, kInvalidLuaTypeId, name };
}

bool LuaSourceDocumentExpiriments3::IsInScope(size_t scope, size_t offset) const
{
    while (scope != std::numeric_limits<size_t>::max())
    {
        if (scopes_[scope].location.start <= offset && offset <= scopes_[scope].location.end) return true;
        scope = scopes_[scope].parent;
    }
    return false;
}

Type LuaSourceDocumentExpiriments3::FindNameType(std::string_view name, size_t offset) const
{
    const Declaration* best = nullptr;
    for (const auto& declaration : declarations_)
    {
        if (declaration.name != name || declaration.location.start > offset || !IsInScope(declaration.scope, offset)) continue;
        if (!best || declaration.location.start > best->location.start) best = &declaration;
    }
    return best ? best->type : Type{};
}

bool LuaSourceDocumentExpiriments3::FindMember(Type type, Member& result) const
{
    if (!userTypeInfo_ || type.kind != Kind::UserType) return false;
    auto index = userTypeInfo_->GetDataIndex(type.id);
    if (!index.IsValid()) return false;
    const auto& names = userTypeInfo_->GetUserTypeFieldNames(index);
    const auto& kinds = userTypeInfo_->GetUserTypeFieldMemberKinds(index);
    const auto& returns = userTypeInfo_->GetUserTypeFieldResultTypeIds(index);
    const auto& args = userTypeInfo_->GetUserTypeFieldArgumentTypeIds(index);
    for (size_t i = 0; i < names.size(); ++i)
    {
        if (names[i] != result.name) continue;
        result.memberKind = kinds[i];
        const auto resultId = i < returns.size() ? returns[i] : kInvalidLuaTypeId;
        auto makeResultType = [this](uint32_t id) {
            if (id == kNativeNumberLuaTypeId) return Type{ Kind::Number, id, "number" };
            if (id == kNativeStringLuaTypeId) return Type{ Kind::String, id, "string" };
            if (id == kNativeBooleanLuaTypeId) return Type{ Kind::Boolean, id, "boolean" };
            if (id == kNilLuaTypeId) return Type{ Kind::Nil, id, "nil" };
            if (id == kNativeFunctionLuaTypeId) return Type{ Kind::Function, id, "function" };
            if (userTypeInfo_) {
                auto nested = userTypeInfo_->GetDataIndex(id);
                if (nested.IsValid()) return Type{ Kind::UserType, id, userTypeInfo_->GetUserTypeName(nested) };
            }
            return Type{ Kind::Unknown, id, {} };
        };
        result.returnType = makeResultType(resultId);
        result.type = IsMemberKindCallable(kinds[i])
            ? Type{ Kind::Function, kNativeFunctionLuaTypeId, "function" }
            : result.returnType;
        if (i < args.size())
            for (auto id : args[i]) result.argumentTypes.emplace_back(Type{ Kind::Unknown, id, {} });
        return true;
    }
    return false;
}

void LuaSourceDocumentExpiriments3::AddDiagnostic(std::vector<Diagnostic>& target, DiagnosticCode code,
    SourceLocation location, std::string message)
{
    target.push_back({ code, location, std::move(message) });
}

void LuaSourceDocumentExpiriments3::ResolveChain(Chain& chain)
{
    chain.rootType = FindNameType(chain.rootName, chain.rootLocation.start);
    if (!chain.rootType.IsKnown())
    {
        AddDiagnostic(chain.diagnostics, DiagnosticCode::UnknownSymbol, chain.rootLocation,
                      "Unrecognized symbol '" + std::string(chain.rootName) + "'");
        return;
    }
    Type current = chain.rootType;
    for (auto& member : chain.members)
    {
        if (current.kind != Kind::UserType)
        {
            AddDiagnostic(member.diagnostics, DiagnosticCode::CannotIndexValue, member.location,
                          "Cannot index into this value");
            break;
        }
        if (!FindMember(current, member))
        {
            AddDiagnostic(member.diagnostics, DiagnosticCode::UnknownMember, member.location,
                          "Unknown member '" + std::string(member.name) + "'");
            break;
        }
        if (member.access == IndexExpressionType::Method && !IsMemberKindMethodAccessed(member.memberKind))
            AddDiagnostic(member.diagnostics, DiagnosticCode::InvalidAccessOperator, member.location,
                          "Use '.' to access this member");
        if (member.access == IndexExpressionType::Dot && IsMemberKindMethodAccessed(member.memberKind))
            AddDiagnostic(member.diagnostics, DiagnosticCode::InvalidAccessOperator, member.location,
                          "Use ':' to call this member function");
        if (member.invoked && !IsMemberKindCallable(member.memberKind))
            AddDiagnostic(member.diagnostics, DiagnosticCode::ValueNotCallable, member.location,
                          "This value is not callable");
        current = member.invoked && IsMemberKindCallable(member.memberKind)
            ? member.returnType : member.type;
    }
}

void LuaSourceDocumentExpiriments3::Resolve()
{
    for (auto& declaration : declarations_)
    {
        if (!declaration.typeName.empty()) declaration.type = ResolveTypeName(declaration.typeName);
        if (declaration.typeName.size() && declaration.type.kind == Kind::Invalid)
            AddDiagnostic(diagnostics_, DiagnosticCode::UnknownType, declaration.typeLocation,
                          "Unknown type '" + std::string(declaration.typeName) + "'");
    }
    for (auto& chain : chains_)
    {
        ResolveChain(chain);
        diagnostics_.insert(diagnostics_.end(), chain.diagnostics.begin(), chain.diagnostics.end());
        for (const auto& member : chain.members)
            diagnostics_.insert(diagnostics_.end(), member.diagnostics.begin(), member.diagnostics.end());
    }
}

LuaSourceDocumentExpiriments3::QueryResult LuaSourceDocumentExpiriments3::QueryAtByte(size_t byteOffset) const
{
    QueryResult result;
    const Chain* best = nullptr;
    for (const auto& chain : chains_)
        if (chain.Contains(byteOffset) && (!best || chain.location.Length() < best->location.Length())) best = &chain;
    if (!best) return result;
    result.chain = best;
    for (const auto& member : best->members)
        if (member.location.Contains(byteOffset)) { result.activeMember = &member; break; }
    for (const auto& diagnostic : diagnostics_)
        if (diagnostic.location.Contains(byteOffset) || diagnostic.location.Overlaps(best->location)) result.diagnostics.push_back(&diagnostic);
    return result;
}

} // namespace ui
#endif
