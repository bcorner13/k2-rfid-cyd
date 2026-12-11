#include <temp_text.h>
#include <dropdown_match.h>
#include <color_names.h>
#include <ui/screens/screen_main.h>
#include <spool_data.h>
#include <filament_db.h>
#include <cstring>

// Return black text for light backgrounds, white for dark
static lv_color_t contrasting_text_color(uint32_t bg_hex) {
    uint8_t r = (bg_hex >> 16) & 0xFF;
    uint8_t g = (bg_hex >> 8) & 0xFF;
    uint8_t b = bg_hex & 0xFF;
    float luminance = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
    return (luminance > 0.5f) ? lv_color_black() : lv_color_white();
}

// Return the nth option (newline-separated) into buf for display
static void get_dropdown_option_at(lv_obj_t* dropdown, uint16_t index, char* buf, size_t buf_size) {
    const char* opts = lv_dropdown_get_options(dropdown);
    if (!opts || buf_size == 0) { buf[0] = '\0'; return; }
    for (uint16_t i = 0; i <= index; i++) {
        const char* start = opts;
        while (*opts != '\0' && *opts != '\n') opts++;
        if (i == index) {
            size_t len = (size_t)(opts - start);
            if (len >= buf_size) len = buf_size - 1;
            memcpy(buf, start, len);
            buf[len] = '\0';
            return;
        }
        if (*opts == '\0') break;
        opts++;
    }
    buf[0] = '\0';
}

// Find dropdown index: exact match, or first option that starts with target (for truncated tag type e.g. "CR-PL" -> "CR-PLA")
static uint16_t find_dropdown_option_index(lv_obj_t* dropdown, const std::string& target_option) {
    return findDropdownOption(lv_dropdown_get_options(dropdown), target_option);
}

void ScreenMain::init() {
    screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(screen, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);

    /* --- Grid: status bar | content row | grey line | bottom buttons --- */
    static lv_coord_t row_dsc[] = {24, LV_GRID_FR(1), 4, 100, LV_GRID_TEMPLATE_LAST};
    static lv_coord_t col_dsc[] = {LV_GRID_FR(1), 4, LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    lv_obj_set_layout(screen, LV_LAYOUT_GRID);
    lv_obj_set_grid_dsc_array(screen, col_dsc, row_dsc);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_pad_row(screen, 0, 0);
    lv_obj_set_style_pad_column(screen, 0, 0);

    /* --- Status bar (row 0, all 3 cols) --- */
    statusBar = lv_obj_create(screen);
    lv_obj_set_style_bg_color(statusBar, lv_color_hex(0x1E1E1E), 0);
    lv_obj_set_style_border_width(statusBar, 0, 0);
    lv_obj_set_style_radius(statusBar, 0, 0);
    lv_obj_set_style_pad_hor(statusBar, 8, 0);
    lv_obj_set_style_pad_ver(statusBar, 0, 0);
    lv_obj_clear_flag(statusBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_grid_cell(statusBar, LV_GRID_ALIGN_STRETCH, 0, 3, LV_GRID_ALIGN_STRETCH, 0, 1);
    lv_obj_set_flex_flow(statusBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(statusBar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Ghosted empty battery until the first gauge reading (none = stays ghosted); see updateBattery().
    labelBattStatus = lv_label_create(statusBar);
    lv_obj_set_style_text_font(labelBattStatus, &lv_font_montserrat_14, 0);
    updateBattery(battery::Status{});

    // Operation status (center of top bar). Moved out of the 100px bottom row, where it
    // overflowed and was scrolled out of view.
    labelWriteStatus = lv_label_create(statusBar);
    lv_label_set_text(labelWriteStatus, "Ready");
    lv_obj_set_style_text_font(labelWriteStatus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(labelWriteStatus, lv_color_hex(0xC0C0C0), 0);
    lv_obj_add_flag(labelWriteStatus, LV_OBJ_FLAG_CLICKABLE);  // tap to dismiss error

    labelWifiStatus = lv_label_create(statusBar);
    lv_label_set_text(labelWifiStatus, LV_SYMBOL_WIFI " No WiFi");
    lv_obj_set_style_text_font(labelWifiStatus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(labelWifiStatus, lv_color_hex(0x606060), 0);

    /* --- Grey horizontal line above buttons (row 2) --- */
    lv_obj_t* lineH = lv_obj_create(screen);
    lv_obj_set_size(lineH, LV_PCT(100), 4);
    lv_obj_set_style_bg_color(lineH, lv_color_hex(0x808080), 0);
    lv_obj_set_style_border_width(lineH, 0, 0);
    lv_obj_set_style_radius(lineH, 0, 0);
    lv_obj_set_grid_cell(lineH, LV_GRID_ALIGN_STRETCH, 0, 3, LV_GRID_ALIGN_STRETCH, 2, 1);

    /* --- Left area: color block (tap opens color picker) (row 1) --- */
    lv_obj_t* leftPanel = lv_obj_create(screen);
    lv_obj_set_style_bg_opa(leftPanel, 0, 0);
    lv_obj_set_style_border_width(leftPanel, 0, 0);
    lv_obj_set_grid_cell(leftPanel, LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    lv_obj_set_flex_flow(leftPanel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(leftPanel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    colorBlock = lv_obj_create(leftPanel);
    lv_obj_set_size(colorBlock, 200, 160);
    lv_obj_set_style_bg_color(colorBlock, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(colorBlock, 2, 0);
    lv_obj_set_style_border_color(colorBlock, lv_color_hex(0x404040), 0);
    lv_obj_set_style_radius(colorBlock, 8, 0);
    lv_obj_add_flag(colorBlock, LV_OBJ_FLAG_CLICKABLE);

    labelHexColor = lv_label_create(colorBlock);
    lv_label_set_text(labelHexColor, "White\n#FFFFFF");
    lv_label_set_long_mode(labelHexColor, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(labelHexColor, 180);
    lv_obj_set_style_text_align(labelHexColor, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(labelHexColor, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(labelHexColor, lv_color_black(), 0);
    lv_obj_set_align(labelHexColor, LV_ALIGN_CENTER);

    /* --- Vertical grey divider (content area only, row 1) --- */
    lv_obj_t* lineV = lv_obj_create(screen);
    lv_obj_set_size(lineV, 4, LV_PCT(100));
    lv_obj_set_style_bg_color(lineV, lv_color_hex(0x808080), 0);
    lv_obj_set_style_border_width(lineV, 0, 0);
    lv_obj_set_style_radius(lineV, 0, 0);
    lv_obj_set_grid_cell(lineV, LV_GRID_ALIGN_STRETCH, 1, 1, LV_GRID_ALIGN_STRETCH, 1, 1);

    /* --- Right area: brand, type, volume (row 1) --- */
    lv_obj_t* rightPanel = lv_obj_create(screen);
    lv_obj_set_style_bg_opa(rightPanel, 0, 0);
    lv_obj_set_style_border_width(rightPanel, 0, 0);
    lv_obj_set_grid_cell(rightPanel, LV_GRID_ALIGN_STRETCH, 2, 1, LV_GRID_ALIGN_STRETCH, 1, 1);
    lv_obj_set_flex_flow(rightPanel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(rightPanel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(rightPanel, 16, 0);
    lv_obj_set_style_pad_row(rightPanel, 8, 0);

    labelName = lv_label_create(rightPanel);
    lv_label_set_text(labelName, "Generic PLA");
    lv_obj_set_width(labelName, LV_PCT(100));
    lv_label_set_long_mode(labelName, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(labelName, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(labelName, lv_color_hex(0x333333), 0);

    ddBrand = lv_dropdown_create(rightPanel);
    {
        String opts = filamentDB.getBrandOptionsForDropdown();
        lv_dropdown_set_options(ddBrand, opts.isEmpty() ? "Generic" : opts.c_str());
    }
    lv_obj_set_width(ddBrand, LV_PCT(100));
    lv_obj_set_style_text_font(ddBrand, &lv_font_montserrat_20, 0);

    ddType = lv_dropdown_create(rightPanel);
    {
        String opts = filamentDB.getMaterialTypeOptionsForDropdown();
        lv_dropdown_set_options(ddType, opts.isEmpty() ? "PLA" : opts.c_str());
    }
    lv_obj_set_width(ddType, LV_PCT(100));
    lv_obj_set_style_text_font(ddType, &lv_font_montserrat_20, 0);

    // Brand + type alone can't reach e.g. CR-Silk or EN-PLA+ (Creality + PLA has 14 products).
    ddProduct = lv_dropdown_create(rightPanel);
    lv_dropdown_set_options(ddProduct, "-");
    lv_obj_set_width(ddProduct, LV_PCT(100));
    lv_obj_set_style_text_font(ddProduct, &lv_font_montserrat_20, 0);

    labelTemps = lv_label_create(rightPanel);
    lv_label_set_text(labelTemps, "");
    lv_obj_set_width(labelTemps, LV_PCT(100));
    lv_label_set_long_mode(labelTemps, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(labelTemps, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(labelTemps, lv_color_hex(0x606060), 0);

    // Spool size: one toggle per size the tag can carry (cfs_weight.h). The K2 never writes the
    // amount back to the tag, so this is the original spool size, not what is left.
    {
        static const char* map[cfs::kWeightStepCount + 1];
        static char labels[cfs::kWeightStepCount][8];
        for (size_t i = 0; i < cfs::kWeightStepCount; ++i) {
            uint32_t g = cfs::kWeightSteps[i].grams;
            if (g % 1000 == 0) snprintf(labels[i], sizeof(labels[i]), "%ukg", (unsigned)(g / 1000));
            else               snprintf(labels[i], sizeof(labels[i]), "%ug", (unsigned)g);
            map[i] = labels[i];
        }
        map[cfs::kWeightStepCount] = "";
        btnmWeight = lv_buttonmatrix_create(rightPanel);
        lv_buttonmatrix_set_map(btnmWeight, map);
        lv_buttonmatrix_set_button_ctrl_all(btnmWeight, LV_BUTTONMATRIX_CTRL_CHECKABLE);
        lv_buttonmatrix_set_one_checked(btnmWeight, true);
        lv_buttonmatrix_set_button_ctrl(btnmWeight, cfs::kDefaultStepIndex, LV_BUTTONMATRIX_CTRL_CHECKED);
        lv_obj_set_width(btnmWeight, LV_PCT(100));
        lv_obj_set_height(btnmWeight, 52);
        lv_obj_set_style_pad_all(btnmWeight, 4, 0);
        lv_obj_set_style_text_font(btnmWeight, &lv_font_montserrat_20, LV_PART_ITEMS);
    }

    labelSpoolman = lv_label_create(rightPanel);
    lv_label_set_text(labelSpoolman, "");
    lv_obj_set_width(labelSpoolman, LV_PCT(100));
    lv_label_set_long_mode(labelSpoolman, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(labelSpoolman, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(labelSpoolman, lv_color_hex(0x606060), 0);

    /* --- Bottom region: status + Read, Write, Library, Settings (row 3) --- */
    lv_obj_t* bottomArea = lv_obj_create(screen);
    lv_obj_set_style_bg_color(bottomArea, lv_color_hex(0xE8E8E8), 0);
    lv_obj_set_style_border_width(bottomArea, 0, 0);
    lv_obj_set_grid_cell(bottomArea, LV_GRID_ALIGN_STRETCH, 0, 3, LV_GRID_ALIGN_STRETCH, 3, 1);
    lv_obj_set_flex_flow(bottomArea, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bottomArea, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bottomArea, 8, 0);
    lv_obj_clear_flag(bottomArea, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* btnCont = lv_obj_create(bottomArea);
    lv_obj_set_style_bg_opa(btnCont, 0, 0);
    lv_obj_set_style_border_width(btnCont, 0, 0);
    lv_obj_set_style_pad_all(btnCont, 0, 0);   // clear default 8px LVGL pad; prevents label being clipped
    lv_obj_set_flex_flow(btnCont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnCont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(btnCont, 8, 0);
    lv_obj_set_width(btnCont, 400);
    lv_obj_set_height(btnCont, LV_SIZE_CONTENT);
    lv_obj_set_align(btnCont, LV_ALIGN_BOTTOM_MID);

    btnWrite = lv_btn_create(btnCont);
    lv_obj_set_size(btnWrite, 80, 50);
    lv_obj_t* lWrite = lv_label_create(btnWrite);
    lv_label_set_text(lWrite, "WRITE");
    lv_obj_set_align(lWrite, LV_ALIGN_CENTER);
    lv_obj_set_style_text_font(lWrite, &lv_font_montserrat_14, 0);

    btnInventory = lv_btn_create(btnCont);
    lv_obj_set_size(btnInventory, 110, 50);
    lv_obj_t* lInv = lv_label_create(btnInventory);
    lv_label_set_text(lInv, "INVENTORY");
    lv_obj_set_align(lInv, LV_ALIGN_CENTER);
    lv_obj_set_style_text_font(lInv, &lv_font_montserrat_12, 0);

    btnLibrary = lv_btn_create(btnCont);
    lv_obj_set_size(btnLibrary, 60, 50);
    lv_obj_t* lLib = lv_label_create(btnLibrary);
    lv_label_set_text(lLib, LV_SYMBOL_LIST);
    lv_obj_set_align(lLib, LV_ALIGN_CENTER);

    btnSettings = lv_btn_create(btnCont);
    lv_obj_set_size(btnSettings, 60, 50);
    lv_obj_t* lSet = lv_label_create(btnSettings);
    lv_label_set_text(lSet, LV_SYMBOL_SETTINGS);
    lv_obj_set_align(lSet, LV_ALIGN_CENTER);
}

void ScreenMain::show() {
    lv_screen_load_anim(screen, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
}

void ScreenMain::setWriteStatus(const char* status, bool success, bool neutral) {
    Serial.printf("Status: %s\n", status);
    lv_label_set_text(labelWriteStatus, status);
    if (neutral) {
        lv_obj_set_style_text_color(labelWriteStatus, lv_color_hex(0xC0C0C0), 0);
    } else if (success) {
        lv_obj_set_style_text_color(labelWriteStatus, lv_color_hex(0x00C853), 0);
    } else {
        lv_obj_set_style_text_color(labelWriteStatus, lv_color_hex(0xFF5252), 0);
    }
    lv_obj_invalidate(labelWriteStatus);
}

void ScreenMain::setSpoolmanInfo(const char* text, uint32_t color) {
    lv_label_set_text(labelSpoolman, text);
    lv_obj_set_style_text_color(labelSpoolman, lv_color_hex(color), 0);
}

void ScreenMain::updateStatusBar(bool wifiConnected, int8_t rssi, const char* ssid) {
    // WiFi: green + SSID when connected, grey when not
    if (wifiConnected) {
        char buf[32];
        snprintf(buf, sizeof(buf), LV_SYMBOL_WIFI " %.12s", ssid ? ssid : "");
        lv_label_set_text(labelWifiStatus, buf);
        lv_obj_set_style_text_color(labelWifiStatus, lv_color_hex(0x00C853), 0);
    } else {
        lv_label_set_text(labelWifiStatus, LV_SYMBOL_WIFI " No WiFi");
        lv_obj_set_style_text_color(labelWifiStatus, lv_color_hex(0x606060), 0);
    }
}

void ScreenMain::updateBattery(const battery::Status& s) {
    static const char* const ICONS[] = { LV_SYMBOL_BATTERY_EMPTY, LV_SYMBOL_BATTERY_1, LV_SYMBOL_BATTERY_2,
                                         LV_SYMBOL_BATTERY_3, LV_SYMBOL_BATTERY_FULL };
    const battery::IconStyle icon = battery::iconStyle(s);
    char text[16];
    battery::formatBatteryText(s, text, sizeof(text));   // "" with no gauge
    const bool charging = s.present && s.charge == battery::ChargeState::Charging;
    lv_label_set_text_fmt(labelBattStatus, "%s%s%s%s", ICONS[icon.bars], charging ? LV_SYMBOL_CHARGE : "",
                          text[0] ? " " : "", text);
    lv_obj_set_style_text_color(labelBattStatus, lv_color_hex(icon.color), 0);
    lv_obj_set_style_text_opa(labelBattStatus, icon.ghost ? LV_OPA_40 : LV_OPA_COVER, 0);
}

void ScreenMain::update(const SpoolData& data) {
    const std::string& name = data.getDisplayName();
    lv_label_set_text(labelName, name.empty() ? data.getType().c_str() : name.c_str());

    lv_dropdown_set_selected(ddBrand, find_dropdown_option_index(ddBrand, data.getBrand()));
    lv_dropdown_set_selected(ddType, find_dropdown_option_index(ddType, data.getType()));
    {
        String opts = filamentDB.getProductOptionsForDropdown(data.getBrand().c_str(), data.getType().c_str());
        lv_dropdown_set_options(ddProduct, opts.isEmpty() ? "-" : opts.c_str());
        lv_dropdown_set_selected(ddProduct, find_dropdown_option_index(ddProduct, data.getDisplayName()));
    }

    lv_obj_set_style_bg_color(colorBlock, lv_color_hex(data.getColorHex()), 0);
    lv_obj_set_style_text_color(labelHexColor, contrasting_text_color(data.getColorHex()), 0);
    {   // Temperatures of the selected profile (a tag read back resolves to the DB entry it names)
        FilamentProfile p;
        FilamentTemps t;
        if (filamentDB.getProfileById(data.getProfileId().c_str(), p))
            t = {p.nozzle_min, p.nozzle_max, p.nozzle_temp, p.bed_temp};
        char temps[64];
        formatTempsLong(t, temps, sizeof(temps));
        lv_label_set_text(labelTemps, temps);
    }
    {   // "Dark Green\n#212721" from the product's own colour names, else "~Red\n#E00000"
        const String name = filamentDB.productColorName(data.getProfileId().c_str(), data.getColorHex());
        char label[64];
        formatColorLabel(name.c_str(), data.getColorHex(), label, sizeof(label));
        lv_label_set_text(labelHexColor, label);
    }
    // Highlight the matching size; a tag with a size we don't offer (e.g. 600 g) shows none.
    lv_buttonmatrix_clear_button_ctrl_all(btnmWeight, LV_BUTTONMATRIX_CTRL_CHECKED);
    {
        size_t idx = cfs::weightStepIndex(data.getWeight());
        if (cfs::kWeightSteps[idx].grams == data.getWeight())
            lv_buttonmatrix_set_button_ctrl(btnmWeight, idx, LV_BUTTONMATRIX_CTRL_CHECKED);
    }

    lv_obj_invalidate(labelName);
    lv_obj_invalidate(colorBlock);
    lv_obj_invalidate(labelHexColor);
    lv_obj_invalidate(btnmWeight);
    lv_obj_invalidate(ddBrand);
    lv_obj_invalidate(ddType);
    lv_obj_invalidate(ddProduct);
}