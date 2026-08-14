#pragma once

struct ImDrawList;
struct ImVec2;

struct SO2ESPSnapshot {
    float bx, by, tx, ty, distance;
    int screenWidth, screenHeight;
    bool visible;
};

void SO2ESP_Start();
void SO2ESP_SetEnabled(bool enabled);
bool SO2ESP_IsEnabled();
const char* SO2ESP_Status();
void SO2ESP_Update();
int SO2ESP_CopySnapshots(SO2ESPSnapshot* out, int maxCount);
void SO2ESP_Render(ImDrawList* drawList, const ImVec2& displaySize);
