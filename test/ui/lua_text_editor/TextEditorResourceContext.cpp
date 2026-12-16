#include "TextEditorResourceContext.h"

#if IMGUI_ENABLED
#include "TSEditorBridge.h"
#include "../../scripting/ParsedLuaUserTypeInfo.h"

namespace ui {

TextEditorResourceContext::TextEditorResourceContext(TextEditor& editor, const lua::Document& doc,
													 const ParsedLuaUserTypeInfo& userTypes)
	: textEditor(editor), document(doc), userTypeInfo(userTypes)
{
	cursor.byteOffset = TextPositionToByteOffset(document.Source(),
												 textEditor.GetCursorPosition(),
												 textEditor.GetTabSize());
	cursor.editorCoords = textEditor.GetCursorPosition();
	cursor.screenPos = textEditor.CoordinatesToScreenPos(cursor.editorCoords);
}

} // ui

#endif