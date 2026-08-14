#pragma once

struct ImDrawList;
struct ImVec2;

void SO2Script_EnsureDefault();
const char* SO2Script_Status();
void SO2Script_Render(ImDrawList* drawList, const ImVec2& displaySize);
