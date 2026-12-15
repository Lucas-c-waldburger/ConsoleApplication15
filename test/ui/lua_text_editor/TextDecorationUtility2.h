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
	};

	enum class UserPaletteIndex : uint8_t
	{
		Function = 0,
		Property = 1,
		Variable = 2,
		Local = 3
	};

	void Update(const TextEditorResourceContext& ctx);
	void Reset(TextEditor& textEditor);

private:
	struct PendingDiagnostic
	{
		lua::Diagnostic diagnostic;
		float cursorInRegionDelta = 0.0f;
	};

	struct DiagnosticCoordinates
	{
		TextEditor::Coordinates start;
		TextEditor::Coordinates end;
		bool operator!() const noexcept { return start >= end; }
	};

	static DiagnosticCoordinates GetDiagnosticCoordinates(const lua::Diagnostic& diagnostic,
														  const TextEditorResourceContext& ctx);

	void UpdateForNoChange(const TextEditorResourceContext& ctx);
	void UpdateForNewText(const TextEditorResourceContext& ctx);
	void UpdateForNewCursorPos(const TextEditorResourceContext& ctx);

	void HandlePendingDiagnostic(const TextEditorResourceContext& ctx);

	void DrawDocumentDiagnosticDecorations(const TextEditorResourceContext& ctx);

	void AddDiagnosticDecoration(const lua::Diagnostic& diagnostic, 
								 const TextEditorResourceContext& ctx);

	std::optional<PendingDiagnostic> pendingDiagnostic_;
};

} // ui

#endif