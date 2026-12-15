#include "LuaTextEditor.h"

#if IMGUI_ENABLED
#include <filesystem>
#include <fstream>
#include "LuaTextEditorCommon.h"
#include "TSEditorBridge.h"
#include "../../scripting/ParsedLuaUserTypeInfo.h"

namespace ui {

namespace {

} // unnamed

LuaTextEditor::LuaTextEditor()
{
    textEditor_.SetLanguageDefinition(TextEditor::LanguageDefinition::Lua());
	textEditor_.SetUserPalette<TextDecorationUtility2::UserPaletteIndex>(
        TextDecorationUtility2::kUserPalette);
}

Result<Void> LuaTextEditor::LoadScriptString(std::string source,
                                             const ParsedLuaUserTypeInfo& userTypeInfo)
{
    loadedFilepath_.clear();
    textEditor_.SetText(source);
	document_.Parse(std::move(source), userTypeInfo);

    return kVoid;
}

Result<Void> LuaTextEditor::LoadScriptFile(std::string filepath, 
                                           const ParsedLuaUserTypeInfo& userTypeInfo)
{
    loadedFilepath_.clear();
    document_.Reset();

    std::ifstream file(filepath, std::ios::in | std::ios::binary | std::ios::ate);

    if (!file.is_open())
    {
        return MAKE_ERROR_FMT("Could not open file at path '{}'", filepath);
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::string content;
    content.resize(size);

    if (!file.read(content.data(), size))
    {
        return MAKE_ERROR_FMT("Error reading file at path '{}'", filepath);
    }

    textEditor_.SetText(content);

    loadedFilepath_ = std::move(filepath);
	document_.Parse(std::move(content), userTypeInfo);

    return kVoid;
}

Result<Void> LuaTextEditor::SaveScriptFile(std::string_view destPath)
{
    std::ofstream file;
    if (!destPath.empty())
    {
        file.open(destPath.data(), std::ios::out | std::ios::binary);
    }
    else
    {
        file.open(destPath, std::ios::out | std::ios::binary);
    }

    if (!file.is_open())
    {
        std::string_view attemptedPath = (!destPath.empty()) 
            ? destPath 
            : std::string_view{ loadedFilepath_ };

        return MAKE_ERROR_FMT("Could not open file at path '{}'", attemptedPath);
    }

    auto data = textEditor_.GetText();

    file.write(data.data(), data.size());

    if (!file.good())
    {
        std::string_view attemptedPath = (!destPath.empty())
            ? destPath
            : std::string_view{ loadedFilepath_ };

        return MAKE_ERROR_FMT("Error writing file at path '{}'", attemptedPath);
    }

    return kVoid;
}

void LuaTextEditor::Render(std::string_view title, const ImVec2& aSize, bool aBorder)
{
    textEditor_.Render(title.data(), aSize, aBorder);
}

void LuaTextEditor::Update(const ParsedLuaUserTypeInfo& userTypeInfo,
                           std::string_view title, const ImVec2& aSize, bool aBorder)
{
	TextEditorResourceContext ctx{ textEditor_, document_, userTypeInfo };

    if (textEditor_.IsTextChanged())
    {
        auto newSource = textEditor_.GetText();

        document_.Parse(std::move(newSource), userTypeInfo);

        //parser_.EditSource(std::move(newSource), userTypeInfo);
    }

	autoCompleteUtility_.Update(ctx);
	textDecorationUtility_.Update(ctx);

    autoCompleteUtility_.Draw(ctx);

    textEditor_.Render(title.data(), aSize, aBorder);

    autoCompleteUtility_.Cleanup(ctx);
}

void LuaTextEditor::SetReadOnly(bool rOnly)
{
    if (rOnly)
    {
        autoCompleteUtility_.Reset(textEditor_);
        textDecorationUtility_.Reset(textEditor_);
        textEditor_.SetAllKeysHandled(true);
    }

    textEditor_.SetReadOnly(rOnly);
}

bool LuaTextEditor::IsReadOnly() const
{
    return textEditor_.IsReadOnly();
}

void LuaTextEditor::Clear()
{
    autoCompleteUtility_.Reset(textEditor_);
    textDecorationUtility_.Reset(textEditor_);
    textEditor_.SetAllKeysHandled(true);
    textEditor_.SetText("");
    loadedFilepath_.clear();
    document_.Clear();
}

//void LuaTextEditor::ResolveDocumentParseErrors()
//{
//    if (!textEditor_.IsGhostTextVisible())
//    {
//        LOG_WARNING("Could not resolve document parse errors: "
//            "ghost text is not visible");
//
//        return;
//    }
//
//    const auto& autoCompData = autoCompleteUtility_.GetAutoCompleteData();
//    if (!autoCompData.IsValid())
//    {
//        LOG_WARNING("Could not resolve document parse errors: "
//            "auto-complete data is invalid");
//
//        return;
//    }
//
//    const auto cursorByteOffset = TextPositionToByteOffset(parser_.GetSourceString(),
//                                                           textEditor_.GetCursorPosition(),
//                                                           textEditor_.GetTabSize());
//    if (cursorByteOffset != autoCompData.expressionStartByte)
//    {
//        LOG_WARNING("Could not resolve document parse errors: "
//            "text editor cursor is not at expression start byte");
//
//        return;
//    }
//
//    auto& parsedDoc = parser_.GetSourceDocument(); 
//    for (const auto& err : parsedDoc.errors)
//    {
//        
//    }
//}

} // ui

#endif
