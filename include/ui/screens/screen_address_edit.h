#pragma once
/**
 * @file screen_address_edit.h
 * @brief Edit + Test the Spoolman URL or printer address (opened from Settings -> Connections).
 * Design: docs/superpowers/specs/2026-12-11-connections-settings-design.md.
 */
#include <lvgl.h>
#include <address_text.h>

class ScreenAddressEdit {
public:
    void open(bool spoolman);   // builds the screen on first use

private:
    void build();
    void close(const char* note);   // back to Settings; note shown there ("" = none)
    void runTest();
    void save();
    void setResult(const char* text, uint32_t color);
    static void onButton(lv_event_t* e);
    static void onTimer(lv_timer_t* t);

    lv_obj_t* screen = nullptr;
    lv_obj_t* labelTitle = nullptr;
    lv_obj_t* ta = nullptr;
    lv_obj_t* labelHint = nullptr;
    lv_obj_t* labelResult = nullptr;
    lv_obj_t* btnTest = nullptr;
    lv_obj_t* btnSave = nullptr;
    lv_obj_t* btnClear = nullptr;
    lv_obj_t* btnCancel = nullptr;
    lv_obj_t* kb = nullptr;
    lv_timer_t* timer = nullptr;

    bool spoolman_ = true;
    bool testing_ = false;
    char tested_[128] = "";           // tidied address of the last finished test
    TestOutcome testedOutcome_ = TestOutcome::Unreachable;
    char testedModel_[16] = "";       // printer: the model code whose database answered
};

extern ScreenAddressEdit screenAddressEdit;
