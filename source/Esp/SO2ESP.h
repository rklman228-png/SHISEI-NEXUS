#pragma once

struct ImDrawList;
struct ImVec2;

void SO2ESP_Start();
void SO2ESP_SetEnabled(bool enabled);
bool SO2ESP_IsEnabled();
const char* SO2ESP_Status();
void SO2ESP_Render(ImDrawList* drawList, const ImVec2& displaySize);
