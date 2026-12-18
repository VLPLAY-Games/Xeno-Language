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

#include "XenoLanguage.h"

#include <algorithm>
#include <map>
#include <memory>
#include <vector>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_task_wdt.h>
#endif

XenoLanguage::XenoLanguage() {
    compiler = new XenoCompiler(security_config);
    vm = new XenoVM(security_config);
    filesystem = nullptr;
    owned_peripherals = xenoESP32Peripherals();
    peripherals = owned_peripherals.get();
    for (const auto& library : xenoStandardLibraries())
        registerLibrary(library);
}

XenoLanguage::~XenoLanguage() {
    gpio_events.reset();
    delete compiler;
    delete vm;
    if (peripherals)
        peripherals->reset();
}

void XenoLanguage::recreateObjects() {
    storage.reset();
    gpio_events.reset();
    if (peripherals)
        peripherals->reset();
    delete compiler;
    delete vm;
    compiler = new XenoCompiler(security_config);
    if (filesystem != nullptr) {
        compiler->setFileSystem(filesystem);
    }
    compiler->libraries = libraries;
    vm = new XenoVM(security_config);
}

bool XenoLanguage::configureFiles(fs::FS& fs, const String& root, bool writable) {
    if (vm->isRunning())
        return false;
    return storage.configureFiles(&fs, root, writable);
}
bool XenoLanguage::configureNVS(const String& name, bool writable) {
    if (vm->isRunning())
        return false;
    return storage.configureNVS(name, writable);
}
void XenoLanguage::allowPower(bool allowed) {
    storage.allowPower(allowed);
}
bool XenoLanguage::registerLibrary(const XenoLibrary& library) {
    auto validName = [](const String& name) {
        if (name.isEmpty() || !(isalpha(name[0]) || name[0] == '_'))
            return false;
        for (size_t i = 1; i < name.length(); ++i)
            if (!(isalnum(name[i]) || name[i] == '_' ||
                  (name[i] == '.' && i + 1 < name.length() && (isalpha(name[i + 1]) || name[i + 1] == '_'))))
                return false;
        return true;
    };
    if (!validName(library.name) || libraries.find(library.name) != libraries.end())
        return false;
    std::vector<String> names;
    for (const auto& function : library.functions) {
        if (!validName(function.name) || !function.invoke || function.parameters.size() > 65535 ||
            std::find(names.begin(), names.end(), function.name) != names.end())
            return false;
        names.push_back(function.name);
    }
    libraries[library.name] = library;
    return true;
}

bool XenoLanguage::compile(const String& source_code) {
    session_source = "";
    session_main_size = 0;
    recreateObjects();
    compiler->compile(source_code);
    return !compiler->compile_error;
}

void XenoLanguage::resetSession() {
    stop();
    session_source = "";
    session_main_size = 0;
    recreateObjects();
}
std::map<String, String> XenoLanguage::getGlobals() const {
    std::map<String, String> values;
    for (const auto& value : vm->variables)
        values[value.first] = vm->convertToString(value.second);
    return values;
}
bool XenoLanguage::isSessionIdle() const {
    return !vm->isRunning() || (vm->main_finished && vm->call_stack.empty() && !vm->sleeping && !vm->waiting_input);
}
bool XenoLanguage::isWaitingForInput() const {
    return vm->waiting_input;
}
bool XenoLanguage::startEvaluation(const String& chunk) {
    if (!isSessionIdle() || session_source.length() + chunk.length() > 65536)
        return false;
    String source = session_source + "\n" + chunk;
    std::unique_ptr<XenoCompiler> candidate(new XenoCompiler(security_config));
    candidate->libraries = libraries;
    candidate->setFileSystem(filesystem);
    candidate->compile(source);
    if (candidate->compile_error)
        return false;
    size_t main_size = candidate->bytecode.size();
    for (const auto& function : candidate->functions)
        main_size = std::min(main_size, static_cast<size_t>(function.second.address));
    // Reject changed import initializers rather than replaying previously executed code.
    if (!session_source.isEmpty()) {
        if (main_size < session_main_size)
            return false;
        auto stringArg = [](uint8_t op) {
            return op == OP_PRINT || op == OP_STORE || op == OP_LOAD || op == OP_PUSH_STRING || op == OP_INPUT || op == OP_CALL ||
                   op == OP_NATIVE_CALL || op == OP_PUSH_VALUE || op == OP_FIELD_GET || op == OP_FIELD_SET;
        };
        for (size_t i = 0; i < session_main_size; ++i) {
            const auto& old = compiler->bytecode[i];
            const auto& next = candidate->bytecode[i];
            if (old.opcode != next.opcode || old.arg2 != next.arg2)
                return false;
            if (stringArg(old.opcode)) {
                if (compiler->string_table[old.arg1] != candidate->string_table[next.arg1])
                    return false;
            } else if (old.arg1 != next.arg1)
                return false;
        }
    }
    if (session_source.isEmpty()) {
        delete compiler;
        compiler = candidate.release();
        if (!begin())
            return false;
    } else {
        vm->running = false;
        vm->stack_pointer = 0;
        size_t metadata = 0;
        for (const auto& f : candidate->functions)
            metadata += 256 + f.second.parameters.size() * 128;
        for (const auto& f : candidate->native_functions)
            metadata += 384 + f.first.length() * 2;
        if (!vm->checkMemory(metadata))
            return false;
        if (!vm->loadFragment(candidate->bytecode, candidate->string_table, session_main_size))
            return false;
        delete compiler;
        compiler = candidate.release();
        vm->setFunctionTable(compiler->functions);
        vm->native_functions = compiler->native_functions;
    }
    session_source = source;
    session_main_size = main_size;
    if (main_size && compiler->bytecode[main_size - 1].opcode == OP_HALT && compiler->bytecode[main_size - 1].arg1 == 0)
        --session_main_size;
    return true;
}
bool XenoLanguage::evaluate(const String& chunk) {
    while (!isSessionIdle()) {
        vm->tick(1, 2000);
        if (vm->isRunning())
            delay(1);
    }
    if (!startEvaluation(chunk))
        return false;
    while (vm->isRunning()) {
        vm->tick(256, 2000);
        if (vm->isRunning() && vm->main_finished && vm->call_stack.empty())
            break;
        if (vm->isRunning())
            delay(1);
    }
    if (vm->runtime_error) {
        vm->stack_pointer = 0;
        vm->call_stack.clear();
        vm->native_roots.clear();
    }
    return !vm->runtime_error;
}

void XenoLanguage::setPeripherals(XenoPeripherals* backend) {
    if (vm->isRunning())
        return;
    if (peripherals)
        peripherals->reset();
    peripherals = backend ? backend : owned_peripherals.get();
    vm->storage = &storage;
    vm->peripherals = peripherals;
}

bool XenoLanguage::begin(bool less_output) {
    if (compiler->compile_error)
        return false;
    gpio_events.reset();
    if (peripherals)
        peripherals->reset();
    event_queue.clear();
    vm->storage = &storage;
    vm->peripherals = peripherals;
    vm->memory_limit = memory_limit;
    vm->event_queue = &event_queue;
    vm->watch_gpio = [this](int pin, int32_t event, int mode) { return attachGPIOEvent(pin, event, mode); };
    vm->unwatch_gpio = [this](int pin) { return detachGPIOEvent(pin); };
    vm->watchdog_hook = watchdog_hook;
    vm->clock_ms = clock_ms;
    vm->clock_us = clock_us;
    size_t admission = sizeof(XenoVM) + security_config.getMaxStackSize() * sizeof(XenoValue) + sizeof(XenoEventQueue) +
                       compiler->getBytecode().size() * sizeof(XenoInstruction) * 2;
    for (const auto& text : compiler->getStringTable())
        admission += sizeof(String) * 2 + 256 + text.length() * 4;
    for (const auto& entry : compiler->getFunctions()) {
        admission += 256 + entry.first.length() * 2;
        for (const auto& name : entry.second.parameters)
            admission += sizeof(String) + 64 + name.length() * 2;
    }
    for (const auto& entry : compiler->native_functions)
        admission +=
            384 + sizeof(XenoNativeFunction) + entry.first.length() * 2 + entry.second.parameters.size() * sizeof(XenoDataType);
    if (peripherals)
        admission += peripherals->memoryUsage();
    if (admission > memory_limit) {
        vm->fail("Program exceeds VM memory budget");
        return false;
    }
    vm->loadProgram(compiler->getBytecode(), compiler->getStringTable(), less_output);
    vm->setFunctionTable(compiler->getFunctions());
    vm->native_functions = compiler->native_functions;
    return vm->isRunning() && vm->checkMemory();
}

void XenoLanguage::finishIfStopped() {
    if (!vm->isRunning() && session_source.isEmpty()) {
        storage.reset();
        gpio_events.reset();
        if (peripherals)
            peripherals->reset();
    }
}
uint32_t XenoLanguage::tick(uint32_t instructions, uint32_t microseconds) {
    uint32_t executed = vm->tick(instructions, microseconds);
    finishIfStopped();
    return executed;
}
bool XenoLanguage::hasError() const {
    return vm->runtime_error || compiler->compile_error;
}
bool XenoLanguage::isWaiting() const {
    return vm->isRunning() && (vm->sleeping || vm->waiting_input || (vm->main_finished && vm->call_stack.empty()));
}
bool XenoLanguage::setMemoryLimit(size_t bytes) {
    if (bytes < 4096 || vm->isRunning())
        return false;
    memory_limit = bytes;
    vm->memory_limit = bytes;
    return true;
}
size_t XenoLanguage::getMemoryUsage() const {
    return vm->memoryUsage();
}
size_t XenoLanguage::getPeakMemoryUsage() const {
    return vm->memory_peak;
}
size_t XenoLanguage::collectGarbage() {
    return vm->collectGarbage();
}
void XenoLanguage::setWatchdogHook(const std::function<void()>& hook) {
    watchdog_hook = hook;
    vm->watchdog_hook = hook;
}
void XenoLanguage::setClock(const std::function<uint32_t()>& ms, const std::function<uint32_t()>& us) {
    if (!ms || !us || vm->isRunning())
        return;
    clock_ms = ms;
    clock_us = us;
    vm->clock_ms = ms;
    vm->clock_us = us;
}
bool XenoLanguage::attachGPIOEvent(int pin, int32_t type, int mode) {
    const auto& allowed = security_config.getAllowedPins();
    if (pin < 0 || pin > 255 || std::find(allowed.begin(), allowed.end(), pin) == allowed.end())
        return false;
    return gpio_events.attach(event_queue, pin, type, mode);
}
bool XenoLanguage::detachGPIOEvent(int pin) {
    return gpio_events.detach(pin);
}
bool XenoLanguage::postEvent(int32_t type, int32_t value) {
    return event_queue.post({type, value});
}
#ifdef ARDUINO_ARCH_ESP32
bool ARDUINO_ISR_ATTR XenoLanguage::postEventFromISR(int32_t type, int32_t value, bool* wake) {
#else
bool XenoLanguage::postEventFromISR(int32_t type, int32_t value, bool* wake) {
#endif
    return event_queue.postFromISR({type, value}, wake);
}
uint32_t XenoLanguage::getDroppedEvents() const {
    return event_queue.dropped();
}
void XenoLanguage::feedTaskWatchdog() {
#ifdef ARDUINO_ARCH_ESP32
    if (esp_task_wdt_status(nullptr) == ESP_OK)
        esp_task_wdt_reset();
#endif
}
bool XenoLanguage::run(bool less_output) {
    if (!begin(less_output))
        return false;
    vm->run(less_output);
    finishIfStopped();
    return !vm->runtime_error;
}
bool XenoLanguage::compile_and_run(const String& source_code, bool less_output) {
    return compile(source_code) && run(less_output);
}

void XenoLanguage::step() {
    vm->step();
    finishIfStopped();
}

void XenoLanguage::stop() {
    storage.reset();
    gpio_events.reset();
    if (peripherals)
        peripherals->reset();
    vm->stop();
}

bool XenoLanguage::isRunning() const {
    return vm->isRunning();
}

void XenoLanguage::dumpState() {
    vm->dumpState();
}

void XenoLanguage::disassemble() {
    vm->disassemble();
}

void XenoLanguage::printCompiledCode() {
    compiler->printCompiledCode();
}

bool XenoLanguage::setMaxInstructions(uint32_t max_instr) {
    return security_config.setCurrentMaxInstructions(max_instr);
}

const XenoSecurityConfig& XenoLanguage::getSecurityConfig() const {
    return security_config;
}

bool XenoLanguage::setStringLimit(uint16_t length) {
    return security_config.setMaxStringLength(length);
}

bool XenoLanguage::setVariableNameLimit(uint16_t length) {
    return security_config.setMaxVariableNameLength(length);
}

bool XenoLanguage::setExpressionDepth(uint16_t depth) {
    return security_config.setMaxExpressionDepth(depth);
}

bool XenoLanguage::setLoopDepth(uint16_t depth) {
    return security_config.setMaxLoopDepth(depth);
}

bool XenoLanguage::setIfDepth(uint16_t depth) {
    return security_config.setMaxIfDepth(depth);
}

bool XenoLanguage::setStackSize(uint16_t size) {
    return security_config.setMaxStackSize(size);
}

bool XenoLanguage::setAllowedPins(const std::vector<uint8_t>& pins) {
    return security_config.setAllowedPins(pins);
}

bool XenoLanguage::addAllowedPin(uint8_t pin) {
    std::vector<uint8_t> current_pins = security_config.getAllowedPins();

    for (uint8_t existing_pin : current_pins) {
        if (existing_pin == pin) {
            return true;
        }
    }

    current_pins.push_back(pin);
    return security_config.setAllowedPins(current_pins);
}

bool XenoLanguage::removeAllowedPin(uint8_t pin) {
    std::vector<uint8_t> current_pins = security_config.getAllowedPins();

    for (auto it = current_pins.begin(); it != current_pins.end(); ++it) {
        if (*it == pin) {
            current_pins.erase(it);
            return security_config.setAllowedPins(current_pins);
        }
    }
    return false;
}

bool XenoLanguage::validateSecurityConfig() const {
    return security_config.validateConfig();
}

String XenoLanguage::getSecurityLimitsInfo() const {
    return security_config.getSecurityLimitsInfo();
}
