#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "TextEditorResourceContext.h"

namespace ui {

class TextDecorationUtility2
{
public:
	static constexpr TextEditor::Palette kUserPalette{
		IM_COL32(220, 220, 154, 255), // Function
		IM_COL32(241, 241, 241, 255), // Property
		IM_COL32(156, 220, 254, 255), // Variable
		IM_COL32(62, 144, 214, 255), // Local
		IM_COL32(78, 201, 176, 255), // UserTypeHint
		IM_COL32(255, 128, 0, 255), // NumberHint
		IM_COL32(255, 0, 255, 255), // StringHint
		IM_COL32(255, 255, 0, 255), // BooleanHint
		IM_COL32(255, 0, 0, 255), // TableHint
		IM_COL32(255, 255, 255, 255), // FunctionHint
	};

	enum class UserPaletteIndex : uint8_t
	{
		Function = 0,
		Property = 1,
		Variable = 2,
		Local = 3,
		UserTypeHint = 4,
		NumberHint = 5,
		StringHint = 6,
		BooleanHint = 7,
		TableHint = 8,
		FunctionHint = 9
	};

	void Update(const TextEditorResourceContext& ctx);
	void Reset(TextEditor& textEditor);

private:
	struct PendingDiagnostic
	{
		lua::Diagnostic diagnostic;
		float cursorInRegionDelta = 0.0f;
	};

	struct CoordinateSpan
	{
		TextEditor::Coordinates start;
		TextEditor::Coordinates end;
	};

	static CoordinateSpan ToCoordinateSpan(SourceLocation loc, const TextEditorResourceContext& ctx);

	void UpdateForNoChange(const TextEditorResourceContext& ctx);
	void UpdateForNewText(const TextEditorResourceContext& ctx);
	void UpdateForNewCursorPos(const TextEditorResourceContext& ctx);

	void HandlePendingDiagnostic(const TextEditorResourceContext& ctx);

	void SetTypeHintTextColors(const TextEditorResourceContext& ctx);

	void DrawDocumentDiagnosticDecorations(const TextEditorResourceContext& ctx);

	void AddDiagnosticDecoration(const lua::Diagnostic& diagnostic, 
								 const TextEditorResourceContext& ctx);

	std::optional<PendingDiagnostic> pendingDiagnostic_;
};

} // ui

#endif