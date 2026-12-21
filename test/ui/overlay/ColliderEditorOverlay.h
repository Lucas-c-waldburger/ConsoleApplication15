#pragma once
#include "../../FeatureFlags.h"

#if IMGUI_ENABLED
#include <imgui.h> 
#include <vector>
#include "../lua_text_editor/StrongIndex.h"

namespace ui::collider {

//using ShapeID = StrongIndex<0>;
//using ShapeIDVector = StrongIndexVector<ShapeID

class ColliderEditorOverlay
{
public:
	struct Circle
	{
		ImVec2 radius;
		float center = 0.0f;
		ImU32 color = IM_COL32(255, 0, 0, 255);
		float thickness = 2.0f;
	};

	struct Polygon
	{
		std::vector<ImVec2> points;
		ImU32 color = IM_COL32(255, 0, 0, 255);
		float thickness = 2.0f;
	};

private:
};


} // ui::collider

#endif