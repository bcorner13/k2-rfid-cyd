#pragma once
/**
 * @file connection_test.h
 * @brief "Test" button for the Spoolman URL / printer address, run on its own FreeRTOS task so the
 *        screen never waits on the network. Results carry a generation number: a result for a test the
 *        user has walked away from (Cancel, Save, a newer Test) is dropped.
 * Design: docs/superpowers/specs/2026-12-11-connections-settings-design.md.
 */
#include <Arduino.h>
#include <address_text.h>

class ConnectionTest {
public:
    void init();
    /// Spoolman: addr is a tidied base URL. Printer: a tidied host; model is the printer model code.
    /// Returns false if the task isn't running.
    bool start(bool spoolman, const char* addr, const char* model);
    /// True once, when the result of the latest start() arrives. Printer: version = detected model's name,
    /// model = its code (tries every K2 model's file, printer_model.h).
    bool poll(TestOutcome& outcome, char* version, size_t vn, char* model = nullptr, size_t mn = 0);
    void cancel();   // forget the running test; its result will be dropped

private:
    static void workerTask(void* arg);
    QueueHandle_t requests_ = nullptr;
    QueueHandle_t results_ = nullptr;
    uint32_t gen_ = 0;   // UI task only
};

extern ConnectionTest connTest;
