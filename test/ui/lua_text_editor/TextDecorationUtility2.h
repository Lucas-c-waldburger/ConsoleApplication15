#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "TextEditorResourceContext.h"

namespace ui {

class TextDecorationUtility2
{
public:

	void Update(const TextEditorResourceContext& ctx);
	void Reset(const TextEditorResourceContext& ctx);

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