#include "TextEditorResourceContext.h"

#if IMGUI_ENABLED
#include "TSEditorBridge.h"
#include "../../scripting/ParsedLuaUserTypeInfo.h"

namespace ui {

void TextEditorResourceContext::Update()
{
	cursor.byteOffset = TextPositionToByteOffset(document.Source(),
												 textEditor.GetCursorPosition(),
												 textEditor.GetTabSize());
	cursor.editorCoords = textEditor.GetCursorPosition();
	cursor.screenPos = textEditor.CoordinatesToScreenPos(cursor.editorCoords);
}

} // ui

#endif