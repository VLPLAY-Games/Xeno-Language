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

#include <vector>
#include "XenoLanguage.h"

XenoLanguage::XenoLanguage() {
    compiler = new XenoCompiler(security_config);
    vm = new XenoVM(security_config);
    filesystem = nullptr;
    for (const auto& library : xenoStandardLibraries()) registerLibrary(library);
}

XenoLanguage::~XenoLanguage() {
    delete compiler;
    delete vm;
}

void XenoLanguage::recreateObjects() {
    delete compiler;
    delete vm;
    compiler = new XenoCompiler(security_config);
    if (filesystem != nullptr) {
        compiler->setFileSystem(filesystem);
    }
    compiler->libraries = libraries;
    vm = new XenoVM(security_config);
}

bool XenoLanguage::registerLibrary(const XenoLibrary& library) {
    auto validName = [](const String& name) {
        if (name.isEmpty() || !(isalpha(name[0]) || name[0] == '_')) return false;
        for (size_t i = 1; i < name.length(); ++i) if (!(isalnum(name[i]) || name[i] == '_')) return false;
        return true;
    };
    if (!validName(library.name) || libraries.find(library.name) != libraries.end()) return false;
    std::vector<String> names;
    for (const auto& function : library.functions) {
        if (!validName(function.name) || !function.invoke || function.parameters.size() > 65535 ||
            std::find(names.begin(), names.end(), function.name) != names.end()) return false;
        names.push_back(function.name);
    }
    libraries[library.name] = library;
    return true;
}

bool XenoLanguage::compile(const String& source_code) {
    recreateObjects();
    compiler->compile(source_code);
    return !compiler->compile_error;
}

bool XenoLanguage::run(bool less_output) {
    if (compiler->compile_error) return false;
    vm->loadProgram(compiler->getBytecode(), compiler->getStringTable(), less_output);
    vm->setFunctionTable(compiler->getFunctions());
    vm->native_functions = compiler->native_functions;
    if (!vm->isRunning()) return false;
    vm->run(less_output);
    return !vm->runtime_error;
}

bool XenoLanguage::compile_and_run(const String& source_code, bool less_output) {
    recreateObjects();
    compiler->compile(source_code);
    if (compiler->compile_error) return false;
    vm->loadProgram(compiler->getBytecode(), compiler->getStringTable(), less_output);
    vm->setFunctionTable(compiler->getFunctions());
    vm->native_functions = compiler->native_functions;
    if (!vm->isRunning()) return false;
    vm->run(less_output);
    return !vm->runtime_error;
}

void XenoLanguage::step() {
    vm->step();
}

void XenoLanguage::stop() {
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