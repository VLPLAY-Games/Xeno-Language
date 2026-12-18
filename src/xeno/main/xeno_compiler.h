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

#ifndef SRC_XENO_MAIN_XENO_COMPILER_H_
#define SRC_XENO_MAIN_XENO_COMPILER_H_

#include <FS.h>  // Для работы с файловыми системами

#include <algorithm>
#include <map>
#include <stack>
#include <vector>

#include "../libraries/xeno_library.h"
#include "../security/xeno_security.h"
#include "../xeno_common.h"

class XenoCompiler {
 private:
    std::vector<XenoInstruction> bytecode;
    std::vector<String> string_table;
    std::map<String, XenoValue> variable_map;
    std::map<String, bool> is_array;
    std::vector<IfContext> if_chain_stack;
    std::vector<String> block_stack;
    struct ControlLoop {
        std::vector<int> breaks;
        std::vector<int> continues;
    };
    std::vector<ControlLoop> control_loops;
    std::vector<String> namespaces;
    std::vector<String> local_names;
    String qualifyName(const String& name) const;
    String resolveName(const String& name) const;
    std::vector<LoopInfo> loop_stack;
    std::vector<LoopInfo> while_stack;
    XenoSecurityConfig& security_config;
    XenoSecurity security;

    bool compile_error;
    bool expanding_imports = false;
    bool collecting_signatures = false;
    String expanded_source;
    String import_directory;
    std::map<String, XenoValue> saved_variables;
    std::map<String, bool> saved_arrays;

    // ---- Таблица функций ----
    std::map<String, FunctionInfo> functions;

    // ---- Состояние парсинга функций ----
    bool inside_function_declaration;
    FunctionInfo pending_function;

    // ---- Имена параметров текущей функции ----
    std::vector<String> function_param_names;

    // ---- Отдельный буфер для кода функций ----
    std::vector<XenoInstruction> function_code;
    std::vector<XenoInstruction> current_function_code;
    std::vector<XenoInstruction>* current_output;

    // ---- Поддержка импорта ----
    fs::FS* filesystem;                  // Указатель на файловую систему
    std::vector<String> imported_files;  // Список уже импортированных файлов
    uint16_t import_depth;               // Текущая глубина импорта (для проверки)

    std::map<String, XenoLibrary> libraries;
    std::map<String, XenoNativeFunction> native_functions;
    std::vector<String> imported_libraries;

    struct SimpleCommand {
        const char* name;
        uint8_t opcode;
    };

    static const SimpleCommand simple_commands[];
    static const size_t simple_commands_count;

    friend class XenoLanguage;

    bool validateString(const String& str);
    bool validateVariableName(const String& name);
    String cleanLine(const String& line);
    int addString(const String& str);
    int getVariableIndex(const String& var_name);
    bool isInteger(const String& str);
    bool isFloat(const String& str);
    bool isBool(const String& str);
    bool isQuotedString(const String& str);
    bool isValidVariable(const String& str);
    bool isComparisonOperator(const String& str);
    int getPrecedence(const String& op);
    bool isRightAssociative(const String& op);
    std::vector<String> infixToPostfix(const std::vector<String>& tokens);
    std::vector<String> tokenizeExpression(const String& expr);
    XenoDataType compilePostfix(const std::vector<String>& postfix);
    void compileExpression(const String& expr);
    XenoDataType compileExpressionWithType(const String& expr);
    String extractVariableName(const String& text);
    XenoDataType determineValueType(const String& value);
    XenoValue createValueFromString(const String& str, XenoDataType type);
    void emitInstruction(uint8_t opcode, uint32_t arg1 = 0, uint16_t arg2 = 0);
    int getCurrentAddress();
    void compileLine(const String& line, int line_number);

    void handleArrayCommand(const String& args, int line_number);
    void handleAnalogRead(const String& args, int line_number);
    void handleAnalogWrite(const String& args, int line_number);
    void handleDigitalRead(const String& args, int line_number);
    void handleSetCommand(const String& args, int line_number);

    void parseFunctionDeclaration(const String& args, int line_number);

    // ---- Обработка импорта ----
    void handleImport(const String& args, int line_number);

    // ---- Внутренний метод компиляции строки (без сброса состояния) ----
    void compileStringInternal(const String& source_code, int line_offset = 0);

 protected:
    explicit XenoCompiler(XenoSecurityConfig& config);
    void compile(const String& source_code);
    const std::vector<XenoInstruction>& getBytecode() const;
    const std::vector<String>& getStringTable() const;
    const std::map<String, FunctionInfo>& getFunctions() const {
        return functions;
    }
    void printCompiledCode();

    // Установка файловой системы
    void setFileSystem(fs::FS* fs) {
        filesystem = fs;
    }
};

#endif  // SRC_XENO_XENO_COMPILER_H_
