#pragma once

#include <Arduino.h>
#include <vector>
#include <numeric>
#include <ArduinoJson.h>

// Use the full TaskScheduler.h to get proper implementations
#include <TaskScheduler.h>

#include "hal/hal.h"
#include "api/frame_queue.h"

class DataManager {
public:
    static DataManager& getInstance() {
        static DataManager instance;
        return instance;
    }
    
    // Frames are pushed into `queue`; the API client drains it.
    void init(HAL& hal, Scheduler& scheduler, FrameQueue& queue);
    void setupTasks();
    void loop();
    
private:
    DataManager();
    DataManager(const DataManager&) = delete;
    DataManager& operator=(const DataManager&) = delete;
    
    // Task callbacks
    static void soundSampleCallback();
    static void pmSampleCallback();
    static void co2SampleCallback();
    static void htSampleCallback();
    static void sendDataFrameCallback();
    
    // Mean of a sample window, then clears it. False when the window is empty.
    static bool takeAverage(std::vector<unsigned int>& samples, uint16_t& out);
    void createDataFrame();
    void loadParameters();

    // Parameters set with the "config" command (docs/api.md).
    static constexpr const char* PARAM_TEMP_OFFSET = "temp_offset";      // C, added to readings
    static constexpr const char* PARAM_SOUND_ENABLED = "sound_enabled";  // 0 stops the microphone
    float tempOffset = 0.0f;
    bool soundEnabled = true;

    // Data storage
    std::vector<unsigned int> soundSamples;
    std::vector<unsigned int> pm25Samples;
    std::vector<unsigned int> co2Samples;
    float humidity;
    float temperature;
    bool haveHumTemp = false;

    // Frozen-value detection (S12 reliability baseline).
    Frame lastFrame;
    bool haveLastFrame = false;
    unsigned int frozenFrames = 0;

    FrameQueue* queue = nullptr;

    // Task scheduler
    Scheduler* scheduler;
    
    // Define proper task classes that derive from Task
    class SoundSampleTask : public Task {
        public:
            SoundSampleTask() : Task(SOUND_SAMPLE_TIME, TASK_FOREVER) {}
            bool Callback() override { soundSampleCallback(); return true; }
    } soundSampleTask;
    
    class PMSampleTask : public Task {
        public:
            PMSampleTask() : Task(PM_SAMPLE_TIME, TASK_FOREVER) {}
            bool Callback() override { pmSampleCallback(); return true; }
    } pmSampleTask;
    
    class CO2SampleTask : public Task {
        public:
            CO2SampleTask() : Task(CO2_SAMPLE_TIME, TASK_FOREVER) {}
            bool Callback() override { co2SampleCallback(); return true; }
    } co2SampleTask;
    
    class HTSampleTask : public Task {
        public:
            HTSampleTask() : Task(HT_SAMPLE_TIME, TASK_FOREVER) {}
            bool Callback() override { htSampleCallback(); return true; }
    } htSampleTask;
    
    class SendDataFrameTask : public Task {
        public:
            SendDataFrameTask() : Task(SEND_DATA_TIME, TASK_FOREVER) {}
            bool Callback() override { sendDataFrameCallback(); return true; }
    } sendDataFrameTask;
    
    // References to other subsystems
    HAL* hal;
    
    // Static instance for callbacks
    static DataManager* instance;
    
    // Task timing constants
    static const int SOUND_SAMPLE_TIME = 120;
    static const int PM_SAMPLE_TIME = 400;
    // No PMS frame for this long means the sensor went silent (frames come
    // at least every 2.3 s when it is alive).
    static const unsigned long PM_STALE_MS = 10000;
    bool pmStaleReported = false;
    static const int CO2_SAMPLE_TIME = 2000;
    static const int HT_SAMPLE_TIME = 15000;
    static const int SEND_DATA_TIME = 15000;
}; 