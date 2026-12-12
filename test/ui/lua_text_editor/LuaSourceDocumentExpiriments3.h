#pragma once
#pragma once
#include "../../FeatureFlags.h"
#if IMGUI_ENABLED
#include "LuaSourceParserCommon.h"
#include "TreeNode.h"
#include "TreeCursor.h"
#include "../../scripting/ParsedLuaUserTypeInfo.h"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ui {

namespace detail { struct NilLuaTypeId; }
inline constexpr uint32_t kNilLuaTypeId = TypeInfo<detail::NilLuaTypeId>::hash32;

class LuaSourceDocumentExpiriments3
{
public:
    enum class TypeKind { Unknown, Nil, Number, String, Boolean, UserType, Function, Table, Any, Invalid };
    struct Type {
        TypeKind kind = TypeKind::Unknown;
        uint32_t id = kInvalidLuaTypeId;
        std::string_view name;
        bool IsKnown() const noexcept { return kind != TypeKind::Unknown; }
        bool IsCallable() const noexcept { return kind == TypeKind::Function; }
        bool IsUserType() const noexcept { return kind == TypeKind::UserType; }
    };
    enum class DiagnosticCode { UnknownSymbol, UnknownType, UnknownMember, InvalidAccessOperator, CannotIndexValue, ValueNotCallable, TypeMismatch, InvalidSyntax };
    struct Diagnostic { DiagnosticCode code; SourceLocation location; std::string message; };
    struct Member {
        std::string_view name;
        SourceLocation location;
        IndexExpressionType access = IndexExpressionType::None;
        Type type;
        Type returnType;
        LuaUsertypeMemberKind memberKind = LuaUsertypeMemberKind::Field;
        bool invoked = false;
        std::vector<Type> argumentTypes;
        std::vector<Diagnostic> diagnostics;
    };
    struct Chain {
        SourceLocation location;
        std::string_view rootName;
        SourceLocation rootLocation;
        Type rootType;
        std::vector<Member> members;
        std::vector<Diagnostic> diagnostics;
        bool Contains(size_t byteOffset) const noexcept { return location.start <= byteOffset && byteOffset < location.end; }
    };
    struct Declaration {
        std::string_view name;
        SourceLocation location;
        SourceLocation typeLocation;
        std::string_view typeName;
        Type type;
        size_t scope = 0;
    };
    struct QueryResult {
        const Chain* chain = nullptr;
        const Member* activeMember = nullptr;
        std::vector<const Diagnostic*> diagnostics;
        explicit operator bool() const noexcept { return chain != nullptr; }
    };

    static LuaSourceDocumentExpiriments3 Parse(TreeCursor& rootCursor, const ParsedLuaUserTypeInfo& userTypeInfo = {});
    QueryResult QueryAtByte(size_t byteOffset) const;
    std::string_view Source() const noexcept { return source_; }
    const std::vector<Chain>& Chains() const noexcept { return chains_; }
    const std::vector<Declaration>& Declarations() const noexcept { return declarations_; }
    const std::vector<Diagnostic>& Diagnostics() const noexcept { return diagnostics_; }

private:
    struct Scope { SourceLocation location; size_t parent = static_cast<size_t>(-1); };
    std::string_view source_;
    const ParsedLuaUserTypeInfo* userTypeInfo_ = nullptr;
    std::vector<Scope> scopes_;
    std::vector<Declaration> declarations_;
    std::vector<Chain> chains_;
    std::vector<Diagnostic> diagnostics_;

    void CollectNode(const TreeNode&, size_t);
    void CollectDeclaration(const TreeNode&, size_t);
    void CollectChains(const TreeNode&);
    void Resolve();
    void ResolveChain(Chain&);
    Type ResolveTypeName(std::string_view) const;
    Type FindNameType(std::string_view, size_t) const;
    bool IsInScope(size_t, size_t) const;
    bool FindMember(Type, Member&) const;
    void AddDiagnostic(std::vector<Diagnostic>&, DiagnosticCode, SourceLocation, std::string);
};

} // namespace ui
#endif
