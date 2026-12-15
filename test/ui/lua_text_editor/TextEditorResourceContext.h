#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include "LuaDocument.h"
#include "../../deps/ImGuiColorTextEdit/TextEditor.h"

class ParsedLuaUserTypeInfo;

namespace ui {

struct TextEditorResourceContext
{
	struct CursorData
	{
		size_t byteOffset = 0;
		TextEditor::Coordinates editorCoords;
		ImVec2 screenPos;
	};

	TextEditor& textEditor;
	const lua::Document& document;
	const ParsedLuaUserTypeInfo& userTypeInfo;
	CursorData cursor;

	void Update();
};

} // ui

#endif