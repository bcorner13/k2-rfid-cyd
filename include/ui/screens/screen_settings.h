#pragma once
#include <lvgl.h>

class ScreenSettings {
public:
    void init();
    void show();
    /// Connections panel. spoolmanUrl "" = off; syncText from UIManager::syncStatusText; dot colour 0 = grey.
    void refreshConnections(const char* spoolmanUrl, const char* syncText, uint32_t dotColor, const char* printer);
    void setConnectionsNote(const char* note, uint32_t color);

    lv_obj_t* screen;
    lv_obj_t* btnBack;
    lv_obj_t* swBeep;
    lv_obj_t* btnUpdateDB;
    lv_obj_t* btnSetupWifi;
    lv_obj_t* btnResetWifi;
    lv_obj_t* btnRestart;
    lv_obj_t* btnAbout;
    lv_obj_t* btnRfidRaw;
    lv_obj_t* btnEditSpoolman;
    lv_obj_t* btnEditPrinter;
    lv_obj_t* dotSpoolman;
    lv_obj_t* labelSyncStatus;
    lv_obj_t* labelSpoolmanUrl;
    lv_obj_t* labelPrinter;
    lv_obj_t* labelConnNote;
};

extern ScreenSettings screenSettings;