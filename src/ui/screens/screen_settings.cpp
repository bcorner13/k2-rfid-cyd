#include <ui/screens/screen_settings.h> // Updated include path
#include <config_manager.h> // Updated include path

static void buildConnections(ScreenSettings& s);

void ScreenSettings::init() {
    screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);

    lv_obj_t* title = lv_label_create(screen);
    lv_label_set_text(title, "Settings");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID); // Changed from lv_obj_align
    lv_obj_set_y(title, 20); // Set y offset

    btnBack = lv_btn_create(screen);
    lv_obj_set_size(btnBack, 60, 60);
    lv_obj_set_align(btnBack, LV_ALIGN_TOP_LEFT); // Changed from lv_obj_align
    lv_obj_set_x(btnBack, 20); // Set x offset
    lv_obj_set_y(btnBack, 20); // Set y offset
    lv_obj_t* lblBack = lv_label_create(btnBack);
    lv_label_set_text(lblBack, LV_SYMBOL_LEFT);
    lv_obj_set_align(lblBack, LV_ALIGN_CENTER); // Changed from lv_obj_center

    lv_obj_t* cont = lv_obj_create(screen);
    lv_obj_set_size(cont, 380, 380);
    lv_obj_set_align(cont, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_set_pos(cont, 10, -10);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Beep
    lv_obj_t* p1 = lv_obj_create(cont);
    lv_obj_set_size(p1, LV_PCT(100), 50);
    lv_obj_set_style_bg_opa(p1, 0, 0);
    lv_obj_set_style_border_width(p1, 0, 0);
    lv_obj_t* l1 = lv_label_create(p1);
    lv_label_set_text(l1, "Beep on R/W");
    lv_obj_set_align(l1, LV_ALIGN_LEFT_MID); // Changed from lv_obj_align
    lv_obj_set_x(l1, 0); // Set x offset
    lv_obj_set_style_text_font(l1, &lv_font_montserrat_20, 0);
    swBeep = lv_switch_create(p1);
    lv_obj_set_align(swBeep, LV_ALIGN_RIGHT_MID); // Changed from lv_obj_align
    lv_obj_set_x(swBeep, 0); // Set x offset
    if(config.data.beep_enabled) lv_obj_add_state(swBeep, LV_STATE_CHECKED);

    // Update DB Button
    btnUpdateDB = lv_btn_create(cont);
    lv_obj_set_size(btnUpdateDB, 300, 50);
    lv_obj_t* lUp = lv_label_create(btnUpdateDB);
    lv_label_set_text(lUp, "Update Database");
    lv_obj_set_align(lUp, LV_ALIGN_CENTER); // Changed from lv_obj_center

    // Reset WiFi Button
    btnSetupWifi = lv_btn_create(cont);
    lv_obj_set_size(btnSetupWifi, 300, 50);
    lv_obj_t* lWifiSet = lv_label_create(btnSetupWifi);
    lv_label_set_text(lWifiSet, "Setup WiFi");
    lv_obj_set_align(lWifiSet, LV_ALIGN_CENTER);

    btnResetWifi = lv_btn_create(cont);
    lv_obj_set_size(btnResetWifi, 300, 50);
    lv_obj_t* lWifi = lv_label_create(btnResetWifi);
    lv_label_set_text(lWifi, "Reset WiFi (Clear)");
    lv_obj_set_align(lWifi, LV_ALIGN_CENTER); // Changed from lv_obj_center

    // About Button
    btnAbout = lv_btn_create(cont);
    lv_obj_set_size(btnAbout, 300, 50);
    lv_obj_t* lAbout = lv_label_create(btnAbout);
    lv_label_set_text(lAbout, "About");
    lv_obj_set_align(lAbout, LV_ALIGN_CENTER);

    // RFID Raw Log Button
    btnRfidRaw = lv_btn_create(cont);
    lv_obj_set_size(btnRfidRaw, 300, 50);
    lv_obj_t* lRfidRaw = lv_label_create(btnRfidRaw);
    lv_label_set_text(lRfidRaw, LV_SYMBOL_WIFI "  RFID Raw Log");
    lv_obj_set_align(lRfidRaw, LV_ALIGN_CENTER);

    // Restart Button
    btnRestart = lv_btn_create(cont);
    lv_obj_set_size(btnRestart, 300, 50);
    lv_obj_t* l4 = lv_label_create(btnRestart);
    lv_label_set_text(l4, "Restart Device");
    lv_obj_set_align(l4, LV_ALIGN_CENTER); // Changed from lv_obj_center

    buildConnections(*this);
}


namespace {
lv_obj_t* connLabel(lv_obj_t* parent, const lv_font_t* font, uint32_t color) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_set_width(l, LV_PCT(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, "");
    return l;
}
/// "Spoolman (optional)" ................ [Edit]
lv_obj_t* connHeader(lv_obj_t* parent, const char* title, lv_obj_t** btnEdit) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, LV_PCT(100), 48);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* t = lv_label_create(row);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_20, 0);
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 0, 0);
    *btnEdit = lv_btn_create(row);
    lv_obj_set_size(*btnEdit, 90, 42);
    lv_obj_align(*btnEdit, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_t* l = lv_label_create(*btnEdit);
    lv_label_set_text(l, LV_SYMBOL_EDIT " Edit");
    lv_obj_center(l);
    return row;
}
}  // namespace

/// Right-hand "Connections" panel (design: docs/superpowers/specs/2026-12-11-connections-settings-design.md).
static void buildConnections(ScreenSettings& s) {
    lv_obj_t* p = lv_obj_create(s.screen);
    lv_obj_set_size(p, 390, 380);
    lv_obj_set_align(p, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_set_pos(p, -10, -10);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(p, 4, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = connLabel(p, &lv_font_montserrat_14, 0x606060);
    lv_label_set_text(title, "CONNECTIONS");

    connHeader(p, "Spoolman (optional)", &s.btnEditSpoolman);
    lv_obj_t* st = lv_obj_create(p);   // dot + sync line
    lv_obj_set_size(st, LV_PCT(100), 22);
    lv_obj_set_style_border_width(st, 0, 0);
    lv_obj_set_style_pad_all(st, 0, 0);
    lv_obj_set_style_bg_opa(st, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(st, LV_OBJ_FLAG_SCROLLABLE);
    s.dotSpoolman = lv_obj_create(st);
    lv_obj_set_size(s.dotSpoolman, 12, 12);
    lv_obj_set_style_radius(s.dotSpoolman, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s.dotSpoolman, 0, 0);
    lv_obj_align(s.dotSpoolman, LV_ALIGN_LEFT_MID, 0, 0);
    s.labelSyncStatus = lv_label_create(st);
    lv_obj_set_width(s.labelSyncStatus, 340);
    lv_label_set_long_mode(s.labelSyncStatus, LV_LABEL_LONG_DOT);
    lv_obj_align(s.labelSyncStatus, LV_ALIGN_LEFT_MID, 20, 0);
    s.labelSpoolmanUrl = connLabel(p, &lv_font_montserrat_14, 0x606060);

    connHeader(p, "Printer", &s.btnEditPrinter);
    s.labelPrinter = connLabel(p, &lv_font_montserrat_14, 0x606060);

    s.labelConnNote = connLabel(p, &lv_font_montserrat_14, 0x606060);
    lv_obj_set_style_pad_top(s.labelConnNote, 12, 0);
}

void ScreenSettings::refreshConnections(const char* spoolmanUrl, const char* syncText, uint32_t dotColor,
                                        const char* printer) {
    const bool on = spoolmanUrl && *spoolmanUrl;
    lv_label_set_text(labelSyncStatus, on ? syncText : "Off - tap Edit to connect (optional)");
    lv_obj_set_style_bg_color(dotSpoolman, lv_color_hex(on && dotColor ? dotColor : 0xBDBDBD), 0);
    lv_label_set_text(labelSpoolmanUrl, on ? spoolmanUrl : "");
    const bool hasPrinter = printer && *printer;
    lv_label_set_text(labelPrinter, hasPrinter ? printer : "Not set - needed for Update Database");
    lv_obj_set_style_text_color(labelPrinter, lv_color_hex(hasPrinter ? 0x606060 : 0xC62828), 0);
}

void ScreenSettings::setConnectionsNote(const char* note, uint32_t color) {
    lv_label_set_text(labelConnNote, note ? note : "");
    lv_obj_set_style_text_color(labelConnNote, lv_color_hex(color), 0);
}

void ScreenSettings::show() {
    lv_screen_load_anim(screen, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);
}