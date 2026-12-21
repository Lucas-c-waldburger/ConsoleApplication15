#include "AutoCompleteUtility2.h"

#if IMGUI_ENABLED
#include <ranges>

namespace ui {

namespace {

struct OptionTypeTag
{
	static constexpr std::string_view kFunc = "func";
	static constexpr std::string_view kUser = "user";
	static constexpr std::string_view kBool = "bool";
	static constexpr std::string_view kString = "string";
	static constexpr std::string_view kTable = "table";
	static constexpr std::string_view kNumber = "number";
};

} // unnamed

/** @defgroup FillOptionsPopup @{ */ 

using FillOptionsPopup = AutoCompleteUtility2::FillOptionsPopup;

void FillOptionsPopup::SetInitialPopupSize()
{
	auto longestOption = std::ranges::max_element(options,
		[](const auto& a, const auto& b) { return a.name < b.name; });

	const auto& style = ImGui::GetStyle();

	popupSize = ImVec2(
		ImGui::CalcTextSize(longestOption->name.data(),
							longestOption->name.data() + longestOption->name.size()).x +
							style.WindowPadding.x * 2.0f, 100.0f
	);
}

void FillOptionsPopup::SetInitialPopupPosition(const TextEditorResourceContext& ctx)
{
	const auto [screenX, screenY] = ctx.cursor.screenPos;

	popupPos = ImVec2(screenX, screenY +
					  ImGui::GetTextLineHeightWithSpacing() *
					  ctx.textEditor.GetLineSpacing());

	lastScrollPos = ctx.textEditor.GetScroll();
	lastWindowMin = ctx.textEditor.GetWindowMin();
}

void FillOptionsPopup::UpdatePopupPosition(const TextEditorResourceContext& ctx)
{
	const auto currentScroll = ctx.textEditor.GetScroll();
	const auto currentWindowMin = ctx.textEditor.GetWindowMin();

	popupPos.x -= (currentScroll.x - lastScrollPos.x);
	popupPos.y -= (currentScroll.y - lastScrollPos.y);

	popupPos.x += (currentWindowMin.x - lastWindowMin.x);
	popupPos.y += (currentWindowMin.y - lastWindowMin.y);

	lastScrollPos = currentScroll;
	lastWindowMin = currentWindowMin;
}

bool FillOptionsPopup::IsPopupInsideWindowBounds(const TextEditorResourceContext& ctx) const
{
	const ImVec2 windowMin = ctx.textEditor.GetWindowMin();
	const ImVec2 windowMax = ctx.textEditor.GetWindowMax();

	const ImVec2 popupMin = popupPos;
	const ImVec2 popupMax = ImVec2(
		popupMin.x + popupSize.x,
		popupMin.y + popupSize.y
	);

	return popupMin.x >= windowMin.x &&
		   popupMin.y >= windowMin.y &&
		   popupMax.x <= windowMax.x &&
		   popupMax.y <= windowMax.y;
}

void FillOptionsPopup::SetOptions(std::vector<lua::CompletionItem>&& opts)
{
	options = std::move(opts);
	selectedIndex = (options.empty()) ? 0 : std::min(selectedIndex, options.size() - 1);
}

void FillOptionsPopup::NextOption()
{
	selectedIndex = (selectedIndex + 1) % options.size();
}

void FillOptionsPopup::PrevOption()
{
	selectedIndex = (selectedIndex + options.size() - 1) % options.size();
}

void FillOptionsPopup::Clear()
{
	options.clear();
	selectedIndex = 0;
	popupSize = {};
	popupPos = {};
	lastScrollPos = {};
	lastWindowMin = {};
}
/** @} */

/** @defgroup AutoCompleteUtility @{ */

void AutoCompleteUtility2::Update(const TextEditorResourceContext& ctx)
{
	if (ctx.textEditor.IsTextChanged())
	{
		UpdateForNewText(ctx);
	}
	else if (ctx.textEditor.IsCursorPositionChanged())
	{
		UpdateForNewCursorPos(ctx);
	}

	if (fillOptionsPopup_.HasSelection())
	{
		OverrideTextEditorKeyInputs(ctx);
	}
}

void AutoCompleteUtility2::UpdateForNewText(const TextEditorResourceContext& ctx)
{
	Reset(ctx.textEditor);

	auto newOptions = ctx.document.CompletionsAt(ctx.cursor.byteOffset, 
												 ctx.userTypeInfo);

	stateFlags_ |= StateFlags::FillOptionsRegenerated;

	if (newOptions.items.empty())
	{
		return;
	}

	completionArea_ = { newOptions.prefixStart, ctx.cursor.byteOffset };

	fillOptionsPopup_.SetOptions(std::move(newOptions.items));
	fillOptionsPopup_.SetInitialPopupSize();
	fillOptionsPopup_.SetInitialPopupPosition(ctx);

	if (SetGhostTextFromCurrentSelection(ctx) && !ImGui::IsPopupOpen(FillOptionsPopup::kPopupName))
	{
		ImGui::OpenPopup(FillOptionsPopup::kPopupName);
	}
}

void AutoCompleteUtility2::UpdateForNewCursorPos(const TextEditorResourceContext& ctx)
{
	if (fillOptionsPopup_.HasSelection())
	{
		if (!completionArea_.Contains(ctx.cursor.byteOffset))
		{
			Reset(ctx.textEditor);
		}
	}

	if (!fillOptionsPopup_.HasSelection())
	{
		assert(!ctx.textEditor.IsGhostTextVisible());

		UpdateForNewText(ctx);
	}
}

bool AutoCompleteUtility2::Draw(const TextEditorResourceContext& ctx)
{
	static constexpr ImGuiWindowFlags popupFlags =
		//ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoMove;

	if (ctx.textEditor.IsReadOnly() || !ctx.textEditor.IsGhostTextVisible())
	{
		ctx.textEditor.SetAllKeysHandled(true);

		return false;
	}

	fillOptionsPopup_.UpdatePopupPosition(ctx);
	if (!fillOptionsPopup_.IsPopupInsideWindowBounds(ctx))
	{
		Reset(ctx.textEditor);

		return false;
	}

	assert(fillOptionsPopup_.selectedIndex < fillOptionsPopup_.options.size());
	assert((fillOptionsPopup_.popupSize.x > 0.0f && fillOptionsPopup_.popupSize.y > 0.0f));

	ImGui::SetNextWindowSize(fillOptionsPopup_.popupSize, ImGuiCond_Appearing);
	ImGui::SetNextWindowPos(fillOptionsPopup_.popupPos, ImGuiCond_Always);

	size_t prevSelectionIndex = fillOptionsPopup_.selectedIndex;
	bool committed = false;

	if (ImGui::BeginPopup(FillOptionsPopup::kPopupName, popupFlags))
	{
		for (size_t i = 0; i < fillOptionsPopup_.options.size(); ++i)
		{
			ImGui::PushID(static_cast<int>(i));

			const bool selected = i == fillOptionsPopup_.selectedIndex;

			if (ImGui::MenuItem(fillOptionsPopup_.options[i].name.c_str(),
				nullptr, selected))
			{
				fillOptionsPopup_.selectedIndex = i;
				committed = true;

				ImGui::CloseCurrentPopup();
			}

			ImGui::PopID();
		}

		ImGui::EndPopup();
	}

	if (committed || ImGui::IsKeyPressed(ImGuiKey_Tab))
	{
		assert(fillOptionsPopup_.selectedIndex < fillOptionsPopup_.options.size());

		if (committed)
		{
			SetGhostTextFromCurrentSelection(ctx);
		}

		const auto& option = fillOptionsPopup_.options[fillOptionsPopup_.selectedIndex];

		if (option.kind == lua::CompletionItem::Kind::Method || 
			option.typeId == kNativeFunctionLuaTypeId)
		{
			ctx.textEditor.CommitGhostText("()", 1);
		}
		else
		{
			ctx.textEditor.CommitGhostText();
		}

		Reset(ctx.textEditor);

		stateFlags_ |= StateFlags::GhostTextCommitted;

		return true;
	}

	if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) ||
		ImGui::IsKeyPressed(ImGuiKey_Escape))
	{
		Reset(ctx.textEditor);

		return true;
	}
	else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
	{
		fillOptionsPopup_.PrevOption();
	}
	else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
	{
		fillOptionsPopup_.NextOption();
	}

	const bool newSelectionMadeViaArrowKeys =
		ctx.textEditor.IsGhostTextVisible() &&
		((stateFlags_ & StateFlags::FillOptionsRegenerated) == 0) &&
		prevSelectionIndex != fillOptionsPopup_.selectedIndex;

	if (newSelectionMadeViaArrowKeys)
	{
		SetGhostTextFromCurrentSelection(ctx);
	}

	return false;
}

void AutoCompleteUtility2::Reset(TextEditor& textEditor)
{
	textEditor.ClearGhostText();
	fillOptionsPopup_.Clear();
	completionArea_ = {};
}

void AutoCompleteUtility2::Cleanup(const TextEditorResourceContext& ctx)
{
	ctx.textEditor.SetAllKeysHandled(true);

	if (stateFlags_ & StateFlags::GhostTextCommitted)
	{
		ctx.textEditor.SetIsTextChanged(true);
	}

	stateFlags_ = 0;
}

bool AutoCompleteUtility2::SetGhostTextFromCurrentSelection(const TextEditorResourceContext& ctx)
{
	if (!fillOptionsPopup_.HasSelection())
	{
		return false;
	}

	const auto& selection = fillOptionsPopup_.options[fillOptionsPopup_.selectedIndex];

	const size_t existingLen = std::min(selection.name.size(),
										completionArea_.end - completionArea_.start);

	auto ghostText = std::string_view{ selection.name }.substr(existingLen);

	const auto pos = (ctx.textEditor.IsGhostTextVisible())
		? ctx.textEditor.GetGhostText().position
		: ctx.cursor.editorCoords;

	ctx.textEditor.SetGhostText(pos, ghostText);

	return true;
}

void AutoCompleteUtility2::OverrideTextEditorKeyInputs(const TextEditorResourceContext& ctx)
{
	ctx.textEditor.SetKeyHandled(TextEditor::HandledKeys::Tab, false);
	ctx.textEditor.SetKeyHandled(TextEditor::HandledKeys::UpArrow, false);
	ctx.textEditor.SetKeyHandled(TextEditor::HandledKeys::DownArrow, false);
}

/** @} */

} // ui

#endif