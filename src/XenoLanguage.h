/*
 * Copyright 2025 VL_PLAY Games
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SRC_XENOLANGUAGE_H_
#define SRC_XENOLANGUAGE_H_

#include <FS.h>  // Для файловых систем

#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "xeno/main/xeno_compiler.h"
#include "xeno/main/xeno_vm.h"
#include "xeno/runtime/xeno_gpio_events.h"
#include "xeno/runtime/xeno_peripherals.h"
#include "xeno/runtime/xeno_storage.h"
#include "xeno/security/xeno_security_config.h"

class XenoLanguage {
 private:
    static constexpr const char* xeno_language_version = "v1.0.2";
    static constexpr const char* xeno_language_date = "31.12.2026";
    static constexpr const char* xeno_language_name = "Xeno Language";

    XenoSecurityConfig security_config;

    XenoCompiler* compiler;
    XenoVM* vm;

    std::map<String, XenoLibrary> libraries;
    XenoEventQueue event_queue;
    XenoGPIOEvents gpio_events;
    XenoStorage storage;
    String session_source;
    size_t session_main_size = 0;
    std::unique_ptr<XenoPeripherals> owned_peripherals;
    XenoPeripherals* peripherals = nullptr;
    size_t memory_limit = 128 * 1024;
    std::function<void()> watchdog_hook;
    std::function<uint32_t()> clock_ms = []() { return static_cast<uint32_t>(millis()); };
    std::function<uint32_t()> clock_us = []() { return static_cast<uint32_t>(micros()); };
    fs::FS* filesystem = nullptr;  // Указатель на файловую систему для импорта

    void recreateObjects();
    void finishIfStopped();

    // Запрещаем копирование и присваивание
    XenoLanguage(const XenoLanguage&) = delete;
    XenoLanguage& operator=(const XenoLanguage&) = delete;

 public:
    XenoLanguage();
    ~XenoLanguage();

    // Установка файловой системы для импорта
    void setFileSystem(fs::FS& fs) {
        filesystem = &fs;
    }

    bool configureFiles(fs::FS& fs, const String& root = "/", bool writable = false);
    bool configureNVS(const String& name, bool writable = false);
    void allowPower(bool allowed);
    bool registerLibrary(const XenoLibrary& library);

    bool compile(const String& source_code);
    bool evaluate(const String& chunk);
    bool startEvaluation(const String& chunk);
    bool isSessionIdle() const;
    bool isWaitingForInput() const;
    void resetSession();
    std::map<String, String> getGlobals() const;
    void setPeripherals(XenoPeripherals* backend);
    bool begin(bool less_output = true);
    uint32_t tick(uint32_t instructions = 256, uint32_t microseconds = 2000);
    bool hasError() const;
    bool isWaiting() const;
    bool setMemoryLimit(size_t bytes);
    size_t getMemoryUsage() const;
    size_t getPeakMemoryUsage() const;
    size_t collectGarbage();
    void setWatchdogHook(const std::function<void()>& hook);
    void setClock(const std::function<uint32_t()>& milliseconds, const std::function<uint32_t()>& microseconds);
    bool attachGPIOEvent(int pin, int32_t type, int mode);
    bool detachGPIOEvent(int pin);
    bool postEvent(int32_t type, int32_t value);
    bool postEventFromISR(int32_t type, int32_t value, bool* wake = nullptr);
    uint32_t getDroppedEvents() const;
    static void feedTaskWatchdog();
    bool run(bool less_output = true);
    void step();
    void stop();
    bool isRunning() const;
    void dumpState();
    void disassemble();
    void printCompiledCode();

    bool compile_and_run(const String& source_code, bool less_output = true);

    bool setMaxInstructions(uint32_t max_instr);

    const XenoSecurityConfig& getSecurityConfig() const;

    bool setStringLimit(uint16_t length);
    bool setVariableNameLimit(uint16_t length);
    bool setExpressionDepth(uint16_t depth);
    bool setLoopDepth(uint16_t depth);
    bool setIfDepth(uint16_t depth);
    bool setStackSize(uint16_t size);
    bool setAllowedPins(const std::vector<uint8_t>& pins);
    bool addAllowedPin(uint8_t pin);
    bool removeAllowedPin(uint8_t pin);

    // Новые методы для настройки импорта
    bool setImportDepth(uint16_t depth) {
        return security_config.setMaxImportDepth(depth);
    }
    bool setImportCount(uint16_t count) {
        return security_config.setMaxImportCount(count);
    }

    bool validateSecurityConfig() const;

    String getSecurityLimitsInfo() const;

    uint16_t getMaxStringLength() const {
        return security_config.getMaxStringLength();
    }
    uint16_t getMaxVariableNameLength() const {
        return security_config.getMaxVariableNameLength();
    }
    uint16_t getMaxExpressionDepth() const {
        return security_config.getMaxExpressionDepth();
    }
    uint16_t getMaxLoopDepth() const {
        return security_config.getMaxLoopDepth();
    }
    uint16_t getMaxIfDepth() const {
        return security_config.getMaxIfDepth();
    }
    uint16_t getMaxStackSize() const {
        return security_config.getMaxStackSize();
    }
    uint32_t getCurrentMaxInstructions() const {
        return security_config.getCurrentMaxInstructions();
    }
    const std::vector<uint8_t>& getAllowedPins() const {
        return security_config.getAllowedPins();
    }
    uint16_t getMaxImportDepth() const {
        return security_config.getMaxImportDepth();
    }
    uint16_t getMaxImportCount() const {
        return security_config.getMaxImportCount();
    }

    static constexpr uint16_t getMinStringLength() {
        return XenoSecurityConfig::getMinStringLength();
    }
    static constexpr uint16_t getMaxStringLengthLimit() {
        return XenoSecurityConfig::getMaxStringLengthLimit();
    }
    static constexpr uint16_t getMinVariableNameLength() {
        return XenoSecurityConfig::getMinVariableNameLength();
    }
    static constexpr uint16_t getMaxVariableNameLengthLimit() {
        return XenoSecurityConfig::getMaxVariableNameLengthLimit();
    }
    static constexpr uint16_t getMinExpressionDepth() {
        return XenoSecurityConfig::getMinExpressionDepth();
    }
    static constexpr uint16_t getMaxExpressionDepthLimit() {
        return XenoSecurityConfig::getMaxExpressionDepthLimit();
    }
    static constexpr uint16_t getMinLoopDepth() {
        return XenoSecurityConfig::getMinLoopDepth();
    }
    static constexpr uint16_t getMaxLoopDepthLimit() {
        return XenoSecurityConfig::getMaxLoopDepthLimit();
    }
    static constexpr uint16_t getMinIfDepth() {
        return XenoSecurityConfig::getMinIfDepth();
    }
    static constexpr uint16_t getMaxIfDepthLimit() {
        return XenoSecurityConfig::getMaxIfDepthLimit();
    }
    static constexpr uint16_t getMinStackSize() {
        return XenoSecurityConfig::getMinStackSize();
    }
    static constexpr uint16_t getMaxStackSizeLimit() {
        return XenoSecurityConfig::getMaxStackSizeLimit();
    }
    static constexpr uint32_t getMinInstructionsLimit() {
        return XenoSecurityConfig::getMinInstructionsLimit();
    }
    static constexpr uint32_t getMaxInstructionsLimitValue() {
        return XenoSecurityConfig::getMaxInstructionsLimitValue();
    }
    static constexpr uint8_t getMinPinNumber() {
        return XenoSecurityConfig::getMinPinNumber();
    }
    static constexpr uint8_t getMaxPinNumber() {
        return XenoSecurityConfig::getMaxPinNumber();
    }
    static constexpr uint16_t getMinImportDepth() {
        return XenoSecurityConfig::getMinImportDepth();
    }
    static constexpr uint16_t getMaxImportDepthLimit() {
        return XenoSecurityConfig::getMaxImportDepthLimit();
    }
    static constexpr uint16_t getMinImportCount() {
        return XenoSecurityConfig::getMinImportCount();
    }
    static constexpr uint16_t getMaxImportCountLimit() {
        return XenoSecurityConfig::getMaxImportCountLimit();
    }

    static constexpr const char* getLanguageVersion() noexcept {
        return xeno_language_version;
    }
    static constexpr const char* getLanguageDate() noexcept {
        return xeno_language_date;
    }
    static constexpr const char* getLanguageName() noexcept {
        return xeno_language_name;
    }
};

#endif  // SRC_XENOLANGUAGE_H_
