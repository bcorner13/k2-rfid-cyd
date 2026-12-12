#include <ui/screens/screen_address_edit.h>
#include <ui/ui_manager.h>
#include <connection_test.h>
#include <config_manager.h>
#include <spoolman_sync.h>
#include <cstring>

ScreenAddressEdit screenAddressEdit;

namespace {
constexpr uint32_t GREY = 0x606060, GREEN = 0x1B5E20, RED = 0xC62828;

lv_obj_t* makeButton(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* self) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_set_size(b, 170, 50);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, self);
    return b;
}

const char* addrErrorText(AddrError e) {
    switch (e) {
        case AddrError::Https:   return "https isn't supported - use http://";
        case AddrError::TooLong: return "That address is too long";
        case AddrError::Empty:   return "Type an address first";
        case AddrError::BadChars: return "Use only letters, numbers, dots and dashes (plus :port)";
        default:                 return "";
    }
}
}  // namespace

void ScreenAddressEdit::build() {
    screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);

    labelTitle = lv_label_create(screen);
    lv_obj_set_style_text_font(labelTitle, &lv_font_montserrat_24, 0);
    lv_obj_set_pos(labelTitle, 20, 12);

    ta = lv_textarea_create(screen);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, 120);
    lv_obj_set_size(ta, 760, 48);
    lv_obj_set_pos(ta, 20, 48);
    lv_obj_set_style_text_font(ta, &lv_font_montserrat_20, 0);
    lv_obj_add_state(ta, LV_STATE_FOCUSED);   // show the cursor

    labelHint = lv_label_create(screen);
    lv_obj_set_style_text_color(labelHint, lv_color_hex(GREY), 0);
    lv_obj_set_pos(labelHint, 20, 102);

    labelResult = lv_label_create(screen);
    lv_obj_set_style_text_font(labelResult, &lv_font_montserrat_20, 0);
    lv_obj_set_pos(labelResult, 20, 124);

    lv_obj_t* row = lv_obj_create(screen);
    lv_obj_set_size(row, 780, 64);
    lv_obj_set_pos(row, 10, 150);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 4, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    btnTest = makeButton(row, "Test", onButton, this);
    btnSave = makeButton(row, LV_SYMBOL_OK " Save", onButton, this);
    btnClear = makeButton(row, "Clear", onButton, this);
    btnCancel = makeButton(row, "Cancel", onButton, this);

    kb = lv_keyboard_create(screen);
    lv_obj_set_size(kb, 800, 260);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);

    timer = lv_timer_create(onTimer, 200, this);
    lv_timer_pause(timer);
}

void ScreenAddressEdit::open(bool spoolman) {
    if (!screen) build();
    spoolman_ = spoolman;
    testing_ = false;
    tested_[0] = '\0';
    connTest.cancel();
    if (spoolman) {
        lv_label_set_text(labelTitle, "Spoolman address (optional)");
        lv_label_set_text(labelHint, "e.g. spoolman.lan or 192.168.1.20 (http:// and :7912 added for you). Empty = off.");
        lv_textarea_set_text(ta, config.data.spoolman_url.c_str());
    } else {
        lv_label_set_text(labelTitle, "Printer address");
        lv_label_set_text(labelHint, "The K2's IP address or name, e.g. 192.168.1.50. Used by Update Database.");
        lv_textarea_set_text(ta, config.data.printer_ip.c_str());
    }
    lv_textarea_set_placeholder_text(ta, spoolman ? "spoolman.lan" : "192.168.1.50");
    setResult("", GREY);
    lv_obj_clear_state(btnTest, LV_STATE_DISABLED);
    lv_timer_resume(timer);
    lv_screen_load(screen);
}

void ScreenAddressEdit::setResult(const char* text, uint32_t color) {
    lv_label_set_text(labelResult, text);
    lv_obj_set_style_text_color(labelResult, lv_color_hex(color), 0);
}

void ScreenAddressEdit::runTest() {
    char addr[128];
    const char* in = lv_textarea_get_text(ta);
    const AddrError e = spoolman_ ? tidySpoolmanUrl(in, addr, sizeof(addr)) : tidyPrinterHost(in, addr, sizeof(addr));
    if (e != AddrError::Ok) { setResult(addrErrorText(e), RED); return; }
    if (!connTest.start(spoolman_, addr, config.data.printer_model.c_str())) {
        setResult("Test unavailable - restart the device", RED);
        return;
    }
    snprintf(tested_, sizeof(tested_), "%s", addr);   // completed when the result arrives
    testing_ = true;
    lv_obj_add_state(btnTest, LV_STATE_DISABLED);
    setResult("Testing...", GREY);
}

void ScreenAddressEdit::save() {
    char addr[128] = "";
    const char* in = lv_textarea_get_text(ta);
    const AddrError e = spoolman_ ? tidySpoolmanUrl(in, addr, sizeof(addr)) : tidyPrinterHost(in, addr, sizeof(addr));
    if (e != AddrError::Ok && e != AddrError::Empty) { setResult(addrErrorText(e), RED); return; }

    const bool cleared = e == AddrError::Empty;
    const bool testedThis = !testing_ && tested_[0] && strcmp(tested_, addr) == 0;
    if (spoolman_) {
        config.data.spoolman_url = cleared ? "" : addr;
        config.save();
        spoolmanSync.setBaseUrl(config.data.spoolman_url.c_str());
        if (!cleared) spoolmanSync.kick();
    } else {
        config.data.printer_ip = cleared ? "" : addr;
        if (testedThis && testedOutcome_ == TestOutcome::Ok && testedModel_[0])
            config.data.printer_model = testedModel_;   // K2 Plus / Pro / ... as detected by Test
        config.save();
    }
    const char* what = spoolman_ ? "Spoolman" : "Printer";
    char note[64];
    if (cleared)                                       snprintf(note, sizeof(note), "%s address cleared", what);
    else if (!testedThis)                              snprintf(note, sizeof(note), "%s: saved (not tested)", what);
    else if (testedOutcome_ == TestOutcome::Ok)        snprintf(note, sizeof(note), "%s: saved", what);
    else                                               snprintf(note, sizeof(note), "%s: saved - test failed", what);
    close(note);
}

void ScreenAddressEdit::close(const char* note) {
    connTest.cancel();
    testing_ = false;
    lv_timer_pause(timer);
    ui.showSettingsScreen(note);
}

void ScreenAddressEdit::onButton(lv_event_t* e) {
    auto* self = static_cast<ScreenAddressEdit*>(lv_event_get_user_data(e));
    lv_obj_t* b = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (b == self->btnTest)        self->runTest();
    else if (b == self->btnSave)   self->save();
    else if (b == self->btnClear)  { lv_textarea_set_text(self->ta, ""); self->setResult("Save to turn it off", GREY); }
    else if (b == self->btnCancel) self->close("");
}

void ScreenAddressEdit::onTimer(lv_timer_t* t) {
    auto* self = static_cast<ScreenAddressEdit*>(lv_timer_get_user_data(t));
    if (!self->testing_) return;
    TestOutcome o;
    char version[24];
    if (!connTest.poll(o, version, sizeof(version), self->testedModel_, sizeof(self->testedModel_))) return;
    self->testing_ = false;
    self->testedOutcome_ = o;
    lv_obj_clear_state(self->btnTest, LV_STATE_DISABLED);
    char text[64];
    testResultText(self->spoolman_, o, version, text, sizeof(text));
    self->setResult(text, o == TestOutcome::Ok ? GREEN : RED);
}
