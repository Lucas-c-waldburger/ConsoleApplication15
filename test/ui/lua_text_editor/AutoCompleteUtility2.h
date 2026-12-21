#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "TextEditorResourceContext.h"

namespace ui {

class AutoCompleteUtility2
{
public:
	struct FillOptionsPopup
	{
		static constexpr const char* kPopupName = "AutoCompletePopup";

		void SetInitialPopupSize();
		void SetInitialPopupPosition(const TextEditorResourceContext& ctx);
		void UpdatePopupPosition(const TextEditorResourceContext& ctx);
		bool IsPopupInsideWindowBounds(const TextEditorResourceContext& ctx) const;

		bool HasSelection() const noexcept { return selectedIndex < options.size(); }
		void SetOptions(std::vector<lua::CompletionItem>&& opts);
		void NextOption();
		void PrevOption();

		void Clear();

		std::vector<lua::CompletionItem> options;
		ImVec2 popupSize;
		ImVec2 popupPos;
		ImVec2 lastScrollPos;
		ImVec2 lastWindowMin;
		size_t selectedIndex = 0;
	};

	void Reset(TextEditor& textEditor);
	void Update(const TextEditorResourceContext& ctx);
	bool Draw(const TextEditorResourceContext& ctx);
	void Cleanup(const TextEditorResourceContext& ctx);

private:
	enum StateFlags : uint8_t
	{
		FillOptionsRegenerated = 1 << 0,
		GhostTextCommitted = 1 << 1
	};

	void UpdateForNewText(const TextEditorResourceContext& ctx);
	void UpdateForNewCursorPos(const TextEditorResourceContext& ctx);

	bool SetGhostTextFromCurrentSelection(const TextEditorResourceContext& ctx);
	void OverrideTextEditorKeyInputs(const TextEditorResourceContext& ctx);

	FillOptionsPopup fillOptionsPopup_;
	SourceLocation completionArea_;
	uint8_t stateFlags_ = 0;
};


} // ui

#endif