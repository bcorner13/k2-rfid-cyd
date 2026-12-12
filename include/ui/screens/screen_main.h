#pragma once
#include <lvgl.h>
#include "battery_logic.h"

class ScreenMain {
public:
    void init();
    void show();
    void update(const class SpoolData& data);
    void setWriteStatus(const char* status, bool success = false, bool neutral = true);
    void updateStatusBar(bool wifiConnected, int8_t rssi, const char* ssid);
    void updateBattery(const battery::Status& s);   // empty when no gauge is fitted
    void setSpoolmanInfo(const char* text, uint32_t color = 0x606060);

    lv_obj_t* labelSpoolman;    /* tag's Spoolman record; separate from the status bar, which auto-read rewrites */
    lv_obj_t* screen;
    lv_obj_t* btnSettings;
    lv_obj_t* btnLibrary;
    lv_obj_t* btnWrite;
    lv_obj_t* btnInventory;
    lv_obj_t* labelWriteStatus;
    lv_obj_t* btnmWeight;       /* one-checked spool-size buttons (cfs_weight.h) */
    lv_obj_t* labelName;
    lv_obj_t* ddBrand;
    lv_obj_t* ddType;
    lv_obj_t* ddProduct;        /* products for the selected brand + type */
    lv_obj_t* labelTemps;       /* "Nozzle 230-260°C (250) • Bed 70°C" for the selected profile */
    lv_obj_t* colorBlock;       /* colored block, tap opens color picker */
    lv_obj_t* labelHexColor;    /* hex/name label inside colorBlock */

    // Status bar (top 24px row)
    lv_obj_t* statusBar;
    lv_obj_t* labelBattStatus;  /* MAX17048 icon + %; empty with no gauge */
    lv_obj_t* labelWifiStatus;  /* wifi icon + SSID/state */
};

extern ScreenMain screenMain;