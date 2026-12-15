#include "TextDecorationUtility2.h"

#if IMGUI_ENABLED
#include <ranges>
#include "TSEditorBridge.h"

namespace ui {
	
namespace {

constexpr ImColor kErrorUnderlineColor = ImColor(255, 0, 0, 225);
constexpr ImColor kWarningUnderlineColor = ImColor(74, 246, 38, 225);
constexpr float kPendingDiagnosticDelay = 0.8f;

} // unnamed

TextDecorationUtility2::DiagnosticCoordinates 
TextDecorationUtility2::GetDiagnosticCoordinates(const lua::Diagnostic& diagnostic,
												 const TextEditorResourceContext& ctx)
{
	if (diagnostic.span.Length() <= 0 || diagnostic.span.Length() >= ctx.document.Source().size())
	{
		return {};
	}

	return {
		.start = ByteOffsetToCoordinates(ctx.document.Source(),
			diagnostic.span.start, ctx.textEditor.GetTabSize()),
		.end = ByteOffsetToCoordinates(ctx.document.Source(),
			diagnostic.span.end, ctx.textEditor.GetTabSize())
	};
}

void TextDecorationUtility2::UpdateForNoChange(const TextEditorResourceContext& ctx)
{
	HandlePendingDiagnostic(ctx);
}

void TextDecorationUtility2::UpdateForNewText(const TextEditorResourceContext& ctx)
{
	Reset(ctx);
	DrawDocumentDiagnosticDecorations(ctx);
}

void TextDecorationUtility2::UpdateForNewCursorPos(const TextEditorResourceContext& ctx)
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

void TextDecorationUtility2::Update(const TextEditorResourceContext& ctx)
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

void TextDecorationUtility2::Reset(const TextEditorResourceContext& ctx)
{
	ctx.textEditor.ClearTextDecorations();
	ctx.textEditor.ClearTextTooltips();
	ctx.textEditor.ClearTextColorRanges();
	pendingDiagnostic_ = {};
}

void TextDecorationUtility2::HandlePendingDiagnostic(const TextEditorResourceContext& ctx)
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

void TextDecorationUtility2::DrawDocumentDiagnosticDecorations(const TextEditorResourceContext& ctx)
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


void TextDecorationUtility2::AddDiagnosticDecoration(const lua::Diagnostic& diagnostic,
													 const TextEditorResourceContext& ctx)
{
	const auto diagCoords = GetDiagnosticCoordinates(diagnostic, ctx);
	if (!diagCoords)
	{
		return;
	}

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