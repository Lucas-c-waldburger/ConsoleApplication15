#include "TextDecorationUtility.h"

#if IMGUI_ENABLED
#include <ranges>
#include "TSEditorBridge.h"

namespace ui {
	
namespace {

constexpr ImColor kErrorUnderlineColor = ImColor(255, 0, 0, 225);
constexpr ImColor kWarningUnderlineColor = ImColor(74, 246, 38, 225);
constexpr float kPendingDiagnosticDelay = 0.8f;

std::optional<TextDecorationUtility::UserPaletteIndex>
GetUserPaletteIndexForTypeHint(std::string_view text, const ParsedLuaUserTypeInfo& userTypeInfo)
{
	using enum TextDecorationUtility::UserPaletteIndex;

	if (text.empty()) { return std::nullopt; }

	if (auto dataIdx = userTypeInfo.GetDataIndex(text).IsValid()) { return UserTypeHint; }
	if (text == "string") { return StringHint; }
	if (text == "number") { return NumberHint; }
	if (text == "boolean") { return BooleanHint; }
	if (text == "table") { return TableHint; }
	if (text == "function") { return FunctionHint; }

	return std::nullopt;
}

} // unnamed

TextDecorationUtility::CoordinateSpan 
TextDecorationUtility::ToCoordinateSpan(SourceLocation loc, const TextEditorResourceContext& ctx)
{
	if (loc.Length() <= 0 || loc.Length() >= ctx.document.Source().size())
	{
		return {};
	}

	return {
		.start = ByteOffsetToCoordinates(ctx.document.Source(),
			loc.start, ctx.textEditor.GetTabSize()),
		.end = ByteOffsetToCoordinates(ctx.document.Source(),
			loc.end, ctx.textEditor.GetTabSize())
	};
}

void TextDecorationUtility::UpdateForNoChange(const TextEditorResourceContext& ctx)
{
	HandlePendingDiagnostic(ctx);
}

void TextDecorationUtility::UpdateForNewText(const TextEditorResourceContext& ctx)
{
	Reset(ctx.textEditor);
	DrawDocumentDiagnosticDecorations(ctx);
	SetTypeHintTextColors(ctx);
}

void TextDecorationUtility::UpdateForNewCursorPos(const TextEditorResourceContext& ctx)
{
	if (!pendingDiagnostic_)
	{
		return;
	}

	if (!pendingDiagnostic_->diagnostic.span.Contains(ctx.cursor.byteOffset))
	{
		pendingDiagnostic_ = {};

		return;
	}

	HandlePendingDiagnostic(ctx);
}

void TextDecorationUtility::Update(const TextEditorResourceContext& ctx)
{
	if (ctx.textEditor.IsTextChanged())
	{
		UpdateForNewText(ctx);
	}
	else if (ctx.textEditor.IsCursorPositionChanged())
	{
		UpdateForNewCursorPos(ctx);
	}
	else
	{
		UpdateForNoChange(ctx);
	}
}

void TextDecorationUtility::Reset(TextEditor& textEditor)
{
	textEditor.ClearTextDecorations();
	textEditor.ClearTextTooltips();
	textEditor.ClearTextColorRanges();
	pendingDiagnostic_ = {};
}

void TextDecorationUtility::HandlePendingDiagnostic(const TextEditorResourceContext& ctx)
{
	if (!pendingDiagnostic_)
	{
		return;
	}

	pendingDiagnostic_->cursorInRegionDelta += ImGui::GetIO().DeltaTime;
	if (pendingDiagnostic_->cursorInRegionDelta < kPendingDiagnosticDelay)
	{
		return;
	}

	if (std::ranges::contains(ctx.document.Diagnostics(), pendingDiagnostic_->diagnostic))
	{
		AddDiagnosticDecoration(pendingDiagnostic_->diagnostic, ctx);
	}

	pendingDiagnostic_ = {};
}

void TextDecorationUtility::SetTypeHintTextColors(const TextEditorResourceContext& ctx)
{
	for (const auto& typeHintSpan : ctx.document.Bound().typeHintSpans)
	{
		if (typeHintSpan.Length() <= 0 || typeHintSpan.Length() >= ctx.document.Source().size())
		{
			continue;
		}

		const auto typeHintText = 
			ctx.document.Source().substr(typeHintSpan.start, typeHintSpan.Length());

		if (auto paletteIdx = GetUserPaletteIndexForTypeHint(typeHintText, ctx.userTypeInfo))
		{
			const auto hintCoords = ToCoordinateSpan(typeHintSpan, ctx);

			ctx.textEditor.AddTextColorRange(hintCoords.start, hintCoords.end, *paletteIdx);
		}
	}
}

void TextDecorationUtility::DrawDocumentDiagnosticDecorations(const TextEditorResourceContext& ctx)
{
	for (const auto& diagnostic : ctx.document.Diagnostics())
	{
		if (!pendingDiagnostic_ && !ctx.textEditor.IsGhostTextVisible() &&
			diagnostic.span.Contains(ctx.cursor.byteOffset))
		{
			pendingDiagnostic_ = PendingDiagnostic{diagnostic};
			
			continue;
		}

		AddDiagnosticDecoration(diagnostic, ctx);
	}
}


void TextDecorationUtility::AddDiagnosticDecoration(const lua::Diagnostic& diagnostic,
													 const TextEditorResourceContext& ctx)
{
	if (diagnostic.span.Length() <= 0 || diagnostic.span.Length() >= ctx.document.Source().size())
	{
		return;
	}

	const auto diagCoords = ToCoordinateSpan(diagnostic.span, ctx);

	ImColor color = (diagnostic.severity == lua::Severity::Error)
		? kErrorUnderlineColor
		: kWarningUnderlineColor;

	ctx.textEditor.AddTextDecoration(diagCoords.start, diagCoords.end,
		TextEditor::TextDecoration::Type::WavyUnderline,
		color);

	if (!diagnostic.message.empty())
	{
		ctx.textEditor.AddTextTooltip(diagCoords.start, diagnostic.message);
	}
}

} // ui

#endif