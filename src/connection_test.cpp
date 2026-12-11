#include <connection_test.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <network_manager.h>
#include <printer_model.h>

ConnectionTest connTest;

namespace {

constexpr int32_t CONNECT_TIMEOUT_MS = 2000;
constexpr uint16_t READ_TIMEOUT_MS = 3000;
constexpr int MAX_INFO_BYTES = 4096;   // Spoolman's /info is ~400 bytes
constexpr uint32_t WORKER_STACK_BYTES = 8192;

struct Request {
    uint32_t gen;
    bool spoolman;
    char addr[128];
    char model[16];
};

struct Result {
    uint32_t gen;
    TestOutcome outcome;
    char version[24];   // Spoolman: its version. Printer: the detected model's name
    char model[16];     // printer: the code that answered
};

void run(const Request& req, Result& res) {
    res.gen = req.gen;
    res.version[0] = '\0';
    res.model[0] = '\0';
    res.outcome = TestOutcome::Unreachable;
    if (WiFi.status() != WL_CONNECTED) return;

    if (!req.spoolman) {   // try each model's file (K2 Plus / Pro / ...), first bytes only
        const char* codes[8];
        const size_t n = modelCandidates(req.model, codes, 8);
        for (size_t i = 0; i < n; i++) {
            HTTPClient http;
            http.setReuse(false);
            http.setConnectTimeout(CONNECT_TIMEOUT_MS);
            http.setTimeout(READ_TIMEOUT_MS);
            const String url = AppNetwork::buildDBURL(String(req.addr), String(codes[i]));
            if (!http.begin(url)) return;
            http.addHeader("Range", "bytes=0-99");
            const int code = http.GET();
            http.end();
            Serial.printf("ConnTest: GET %s -> %d\n", url.c_str(), code);
            const ProbeStep step = probeStep(code);
            if (step == ProbeStep::Found) {
                snprintf(res.model, sizeof(res.model), "%s", codes[i]);
                snprintf(res.version, sizeof(res.version), "%s", modelName(codes[i]));
                res.outcome = TestOutcome::Ok;
                return;
            }
            res.outcome = classifyPrinter(code);
            if (step == ProbeStep::Stop) return;
        }
        return;
    }

    HTTPClient http;
    http.setReuse(false);
    http.setConnectTimeout(CONNECT_TIMEOUT_MS);
    http.setTimeout(READ_TIMEOUT_MS);
    String url = String(req.addr) + "/api/v1/info";
    if (!http.begin(url)) return;

    const uint32_t started = millis();
    const int code = http.GET();
    Serial.printf("ConnTest: GET %s -> %d (%lu ms)\n", url.c_str(), code, (unsigned long)(millis() - started));
    {
        // Bounded read: a wrong server may stream forever (e.g. the K2's camera on :8080) or send a huge
        // chunked body, and getString() would wait or grow without limit.
        String body;
        if (code == 200) {
            WiFiClient* stream = http.getStreamPtr();
            const uint32_t deadline = millis() + READ_TIMEOUT_MS;
            char buf[256];
            while (stream && (int)body.length() < MAX_INFO_BYTES && (int32_t)(millis() - deadline) < 0 &&
                   (stream->connected() || stream->available())) {
                const int avail = stream->available();
                if (avail <= 0) { delay(10); continue; }
                const int got = stream->readBytes(buf, avail < (int)sizeof(buf) ? avail : (int)sizeof(buf));
                if (got <= 0) break;
                body.concat(buf, got);
            }
        }
        res.outcome = classifySpoolman(code, body.c_str(), res.version, sizeof(res.version));
    }
    http.end();
}

}  // namespace

void ConnectionTest::workerTask(void* arg) {
    ConnectionTest* self = static_cast<ConnectionTest*>(arg);
    Request req;
    for (;;) {
        if (xQueueReceive(self->requests_, &req, portMAX_DELAY) != pdTRUE) continue;
        Result res;
        run(req, res);
        xQueueOverwrite(self->results_, &res);
    }
}

void ConnectionTest::init() {
    requests_ = xQueueCreate(1, sizeof(Request));
    results_ = xQueueCreate(1, sizeof(Result));
    if (!requests_ || !results_ ||
        xTaskCreatePinnedToCore(workerTask, "conntest", WORKER_STACK_BYTES, this, 1, nullptr, 0) != pdPASS) {
        Serial.println("ERROR: connection test task failed to start");
        requests_ = nullptr;
    }
}

bool ConnectionTest::start(bool spoolman, const char* addr, const char* model) {
    if (!requests_) return false;
    Request req;
    req.gen = ++gen_;
    req.spoolman = spoolman;
    snprintf(req.addr, sizeof(req.addr), "%s", addr);
    snprintf(req.model, sizeof(req.model), "%s", model ? model : "");
    xQueueOverwrite(requests_, &req);
    return true;
}

bool ConnectionTest::poll(TestOutcome& outcome, char* version, size_t vn, char* model, size_t mn) {
    if (!results_) return false;
    Result res;
    if (xQueueReceive(results_, &res, 0) != pdTRUE) return false;
    if (res.gen != gen_) return false;   // an abandoned test
    outcome = res.outcome;
    snprintf(version, vn, "%s", res.version);
    if (model && mn) snprintf(model, mn, "%s", res.model);
    return true;
}

void ConnectionTest::cancel() {
    ++gen_;
}
