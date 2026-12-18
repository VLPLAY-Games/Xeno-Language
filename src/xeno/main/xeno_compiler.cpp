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

#include "xeno_compiler.h"

#include <algorithm>
#include <functional>
#include <stack>
#include <vector>

#include "../debug/xeno_debug_tools.h"
#include "../runtime/xeno_types.h"

const XenoCompiler::SimpleCommand XenoCompiler::simple_commands[] = {{"pop", OP_POP},
                                                                     {"add", OP_ADD},
                                                                     {"sub", OP_SUB},
                                                                     {"mul", OP_MUL},
                                                                     {"div", OP_DIV},
                                                                     {"mod", OP_MOD},
                                                                     {"printnum", OP_PRINT_NUM},
                                                                     {"halt", OP_HALT}};

const size_t XenoCompiler::simple_commands_count = sizeof(simple_commands) / sizeof(simple_commands[0]);

// ------------------------------------------------------------------
// Вспомогательные функции для проверки типов (без изменений)
// ------------------------------------------------------------------
static inline bool isNumericType(XenoDataType t) {
    return xenoNumeric(t) || t == TYPE_ANY;
}

static inline bool isCompatibleForAssignment(XenoDataType varType, XenoDataType exprType) {
    if (varType == TYPE_ANY || exprType == TYPE_ANY || varType == exprType)
        return true;
    if (xenoMatchesType(varType, exprType))
        return true;
    return false;
}

static XenoDataType getBinaryResultType(XenoDataType left, XenoDataType right, uint8_t opcode) {
    if (opcode == OP_EQ || opcode == OP_NEQ || opcode == OP_LT || opcode == OP_GT || opcode == OP_LTE || opcode == OP_GTE) {
        return TYPE_BOOL;
    }
    if (opcode == OP_AND || opcode == OP_OR) {
        return TYPE_BOOL;
    }
    if (left == TYPE_ANY || right == TYPE_ANY)
        return TYPE_ANY;
    if (left == TYPE_STRING || right == TYPE_STRING) {
        if (opcode == OP_ADD)
            return TYPE_STRING;
        return TYPE_ANY;
    }
    if (isNumericType(left) && isNumericType(right)) {
        if (left == TYPE_DOUBLE || right == TYPE_DOUBLE)
            return TYPE_DOUBLE;
        if (left == TYPE_UINT64 || right == TYPE_UINT64)
            return TYPE_UINT64;
        if (left == TYPE_INT64 || right == TYPE_INT64)
            return TYPE_INT64;
        if (left == TYPE_FLOAT || right == TYPE_FLOAT) {
            return TYPE_FLOAT;
        } else {
            return TYPE_INT;
        }
    }
    return TYPE_ANY;
}

static bool isValidBinaryOp(XenoDataType left, XenoDataType right, uint8_t opcode) {
    if (left == TYPE_ANY || right == TYPE_ANY)
        return true;
    if (opcode == OP_EQ || opcode == OP_NEQ) {
        return true;
    }
    if (opcode == OP_LT || opcode == OP_GT || opcode == OP_LTE || opcode == OP_GTE) {
        if (isNumericType(left) && isNumericType(right))
            return true;
        if (left == TYPE_STRING && right == TYPE_STRING)
            return true;
        if (left == TYPE_BOOL && right == TYPE_BOOL)
            return true;
        return false;
    }
    if (opcode == OP_AND || opcode == OP_OR) {
        return true;
    }
    if (opcode == OP_ADD) {
        if (isNumericType(left) && isNumericType(right))
            return true;
        if (left == TYPE_STRING || right == TYPE_STRING)
            return true;
        return false;
    }
    if (opcode == OP_SUB || opcode == OP_MUL || opcode == OP_DIV || opcode == OP_POW) {
        return isNumericType(left) && isNumericType(right);
    }
    if (opcode == OP_MOD) {
        return isNumericType(left) && isNumericType(right);
    }
    return false;
}

static bool isValidUnaryOp(XenoDataType operand, uint8_t opcode) {
    switch (opcode) {
        case OP_NEG:
            return isNumericType(operand);
        case OP_NOT:
            return true;
        default:
            return false;
    }
}

// ------------------------------------------------------------------
// Реализация методов компилятора
// ------------------------------------------------------------------

String XenoCompiler::qualifyName(const String& name) const {
    if (namespaces.empty() || name.indexOf('.') >= 0)
        return name;
    String prefix;
    for (const auto& part : namespaces)
        prefix += part + ".";
    return prefix + name;
}

String XenoCompiler::resolveName(const String& name) const {
    if (inside_function_declaration && std::find(local_names.begin(), local_names.end(), name) != local_names.end())
        return name;
    for (size_t depth = namespaces.size(); depth > 0; --depth) {
        String qualified;
        for (size_t i = 0; i < depth; ++i)
            qualified += namespaces[i] + ".";
        qualified += name;
        if (variable_map.find(qualified) != variable_map.end() || functions.find(qualified) != functions.end() ||
            native_functions.find(qualified) != native_functions.end())
            return qualified;
    }
    return name;
}

XenoCompiler::XenoCompiler(XenoSecurityConfig& config) : security_config(config), security(config), compile_error(false) {
    bytecode.reserve(128);
    string_table.reserve(32);
    if_chain_stack.reserve(security_config.getMaxIfDepth());
    loop_stack.reserve(security_config.getMaxLoopDepth());
    while_stack.reserve(security_config.getMaxLoopDepth());
    inside_function_declaration = false;
    current_output = &bytecode;
    function_param_names.clear();
    filesystem = nullptr;
    import_depth = 0;
}

// ---- Публичный compile: сбрасывает состояние и запускает компиляцию ----
void XenoCompiler::compile(const String& source_code) {
    bytecode.clear();
    string_table.clear();
    variable_map.clear();
    is_array.clear();
    if_chain_stack.clear();
    block_stack.clear();
    control_loops.clear();
    namespaces.clear();
    loop_stack.clear();
    while_stack.clear();
    functions.clear();
    native_functions.clear();
    imported_libraries.clear();
    function_code.clear();
    current_function_code.clear();
    function_param_names.clear();
    inside_function_declaration = false;
    current_output = &bytecode;
    compile_error = false;
    for (size_t i = 0; i < source_code.length(); ++i)
        if (source_code[i] == 0) {
            Serial.println("ERROR: NUL byte in source; use an escaped string literal");
            compile_error = true;
            return;
        }
    imported_files.clear();  // очищаем список импортированных при новой компиляции
    import_depth = 0;

    expanded_source = "";
    import_directory = "/";
    expanding_imports = true;
    compileStringInternal(source_code);
    expanding_imports = false;
    if (!namespaces.empty())
        compile_error = true;
    namespaces.clear();
    if (compile_error)
        return;

    // Register all signatures before compiling bodies (forward and mutual calls).
    collecting_signatures = true;
    int start = 0;
    while (start < expanded_source.length() && !compile_error) {
        int end = expanded_source.indexOf('\n', start);
        if (end < 0)
            end = expanded_source.length();
        String line = cleanLine(expanded_source.substring(start, end));
        int space = line.indexOf(' ');
        String command = space < 0 ? line : line.substring(0, space);
        command.toLowerCase();
        if (command == "namespace") {
            String name = line.substring(space + 1);
            name.trim();
            if (!validateVariableName(name)) {
                compile_error = true;
                break;
            }
            namespaces.push_back(name);
        } else if (command == "endnamespace") {
            if (namespaces.empty()) {
                compile_error = true;
                break;
            }
            namespaces.pop_back();
        }
        if (command == "func")
            parseFunctionDeclaration(space < 0 ? "" : line.substring(space + 1), 0);
        start = end + 1;
    }
    collecting_signatures = false;
    if (!namespaces.empty())
        compile_error = true;
    namespaces.clear();
    if (compile_error)
        return;
    compileStringInternal(expanded_source);
    expanded_source = "";

    if (compile_error) {
        Serial.println("Compilation aborted due to errors.");
        return;
    }

    if (!namespaces.empty() || inside_function_declaration || !if_chain_stack.empty() || !loop_stack.empty() ||
        !while_stack.empty()) {
        Serial.println("ERROR: Unclosed function or control block");
        compile_error = true;
        return;
    }

    // Добавляем HALT, если его нет
    if (bytecode.empty() || bytecode.back().opcode != OP_HALT) {
        bytecode.emplace_back(OP_HALT);
    }

    // Добавляем все функции в конец байткода
    if (!function_code.empty()) {
        size_t main_size = bytecode.size();
        for (auto& instr : function_code) {
            if (instr.opcode == OP_JUMP || instr.opcode == OP_JUMP_IF || instr.opcode == OP_SC_AND || instr.opcode == OP_SC_OR)
                instr.arg1 += main_size;
        }
        bytecode.insert(bytecode.end(), function_code.begin(), function_code.end());
        for (auto& entry : functions) {
            FunctionInfo& info = entry.second;
            info.address += main_size;
        }
    }
}

// ---- Внутренний метод: компилирует строку без сброса глобального состояния ----
void XenoCompiler::compileStringInternal(const String& source_code, int line_offset) {
    int line_number = 0 + line_offset;
    int startPos = 0;
    int endPos = source_code.indexOf('\n');

    while (endPos >= 0) {
        String line = source_code.substring(startPos, endPos);
        ++line_number;
        if (!line.isEmpty()) {
            compileLine(line, line_number);
            if (compile_error) {
                return;
            }
        }
        startPos = endPos + 1;
        endPos = source_code.indexOf('\n', startPos);
    }

    String lastLine = source_code.substring(startPos);
    if (!lastLine.isEmpty()) {
        compileLine(lastLine, ++line_number);
    }
}

// ------------------------------------------------------------------
// Обработка импорта
// ------------------------------------------------------------------
void XenoCompiler::handleImport(const String& args, int line_number) {
    String filename = args;
    filename.trim();
    String alias;
    bool quoted = false;
    int alias_position = -1;
    for (size_t i = 0; i < filename.length(); ++i) {
        if (filename[i] == '"')
            quoted = !quoted;
        if (!quoted && filename.substring(i, i + 4) == " as ") {
            alias_position = i;
            break;
        }
    }
    if (quoted) {
        compile_error = true;
        return;
    }
    if (alias_position >= 0) {
        alias = filename.substring(alias_position + 4);
        alias.trim();
        filename = filename.substring(0, alias_position);
        filename.trim();
        if (!validateVariableName(alias)) {
            compile_error = true;
            return;
        }
    }
    if (filename.startsWith("\"") && filename.endsWith("\""))
        filename = filename.substring(1, filename.length() - 1);
    if (filename.isEmpty()) {
        Serial.println("ERROR: Import filename missing");
        compile_error = true;
        return;
    }
    String namespace_prefix = qualifyName("");
    String module_key = namespace_prefix + filename + " as " + alias;
    auto library = libraries.find(filename);
    if (library != libraries.end()) {
        if (std::find(imported_libraries.begin(), imported_libraries.end(), module_key) != imported_libraries.end())
            return;
        if (imported_libraries.size() + imported_files.size() >= security_config.getMaxImportCount()) {
            Serial.println("ERROR: Import count limit exceeded");
            compile_error = true;
            return;
        }
        if (import_depth >= security_config.getMaxImportDepth()) {
            Serial.println("ERROR: Import depth limit exceeded");
            compile_error = true;
            return;
        }
        imported_libraries.push_back(module_key);
        for (const auto& original : library->second.functions) {
            XenoNativeFunction function = original;
            if (!alias.isEmpty()) {
                String prefix = library->second.name + ".";
                if (function.name.startsWith(prefix))
                    function.name = function.name.substring(prefix.length());
                function.name = alias + "." + function.name;
            }
            function.name = namespace_prefix + function.name;
            if (native_functions.find(function.name) != native_functions.end()) {
                Serial.println("ERROR: Imported function name collision");
                compile_error = true;
                return;
            }
            native_functions[function.name] = function;
        }
        ++import_depth;
        auto previous_namespaces = namespaces;
        if (!alias.isEmpty()) {
            expanded_source += "namespace " + alias + "\n";
            namespaces.push_back(alias);
        }
        auto expected_namespaces = namespaces;
        compileStringInternal(library->second.source, line_number);
        if (namespaces != expected_namespaces)
            compile_error = true;
        namespaces = previous_namespaces;
        if (!alias.isEmpty())
            expanded_source += "endnamespace\n";
        --import_depth;
        return;
    }
    if (filesystem == nullptr) {
        Serial.println("ERROR: No filesystem set for import");
        compile_error = true;
        return;
    }

    // Если нет расширения, добавляем .xeno
    if (!filename.endsWith(".xeno")) {
        filename += ".xeno";
    }

    if (!filename.startsWith("/"))
        filename = import_directory + filename;
    std::vector<String> parts;
    int part_start = 0;
    while (part_start < filename.length()) {
        int end = filename.indexOf('/', part_start);
        if (end < 0)
            end = filename.length();
        String part = filename.substring(part_start, end);
        if (part == "..") {
            if (parts.empty()) {
                Serial.println("ERROR: Import path escapes root");
                compile_error = true;
                return;
            }
            parts.pop_back();
        } else if (!part.isEmpty() && part != ".")
            parts.push_back(part);
        part_start = end + 1;
    }
    filename = "";
    for (const String& part : parts)
        filename += "/" + part;
    for (const String& imported : imported_files) {
        if (imported == namespace_prefix + filename + " as " + alias)
            return;
    }

    // Проверка глубины импорта
    if (import_depth >= security_config.getMaxImportDepth()) {
        Serial.print("ERROR: Import depth limit exceeded (max ");
        Serial.print(security_config.getMaxImportDepth());
        Serial.print(") at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    // Проверка количества импортов
    if (imported_files.size() + imported_libraries.size() >= security_config.getMaxImportCount()) {
        Serial.print("ERROR: Import count limit exceeded (max ");
        Serial.print(security_config.getMaxImportCount());
        Serial.print(") at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    // Проверяем, не импортирован ли уже этот файл
    for (const String& f : imported_files) {
        if (f == namespace_prefix + filename + " as " + alias) {
            // Уже импортирован, пропускаем
            return;
        }
    }

    // Открываем файл
    File file = filesystem->open(filename, "r");
    if (!file) {
        Serial.print("ERROR: Cannot open file for import: ");
        Serial.println(filename);
        compile_error = true;
        return;
    }

    // Читаем содержимое
    String content;
    while (file.available()) {
        content += static_cast<char>(file.read());
    }
    file.close();

    // Добавляем в список импортированных
    imported_files.push_back(namespace_prefix + filename + " as " + alias);
    import_depth++;

    // Рекурсивно компилируем содержимое
    String previous_directory = import_directory;
    import_directory = filename.substring(0, filename.lastIndexOf('/') + 1);
    auto previous_namespaces = namespaces;
    if (!alias.isEmpty()) {
        expanded_source += "namespace " + alias + "\n";
        namespaces.push_back(alias);
    }
    auto expected_namespaces = namespaces;
    compileStringInternal(content, line_number);
    if (namespaces != expected_namespaces)
        compile_error = true;
    namespaces = previous_namespaces;
    if (!alias.isEmpty())
        expanded_source += "endnamespace\n";
    import_directory = previous_directory;

    import_depth--;

    if (compile_error) {
        Serial.print("ERROR: Compilation error in imported file: ");
        Serial.println(filename);
    }
}

// ------------------------------------------------------------------
// Компиляция выражений (без изменений)
// ------------------------------------------------------------------

void XenoCompiler::compileExpression(const String& expr) {
    compileExpressionWithType(expr);
}

XenoDataType XenoCompiler::compileExpressionWithType(const String& expr) {
    if (expr.isEmpty() || expr.length() > 1024) {
        Serial.println("ERROR: Invalid expression");
        compile_error = true;
        return TYPE_ANY;
    }

    std::vector<String> tokens = tokenizeExpression(expr);
    std::vector<String> postfix = infixToPostfix(tokens);
    if (compile_error)
        return TYPE_ANY;
    return compilePostfix(postfix);
}

XenoDataType XenoCompiler::compilePostfix(const std::vector<String>& postfix) {
    if (postfix.size() > 100) {
        Serial.println("ERROR: Postfix expression too complex");
        compile_error = true;
        return TYPE_ANY;
    }

    std::stack<XenoDataType> typeStack;
    std::vector<int> short_jumps;

    for (const String& token : postfix) {
        // ---- ОПЕРАНДЫ ----
        if (token == "SC_AND_BEGIN" || token == "SC_OR_BEGIN") {
            if (typeStack.empty()) {
                compile_error = true;
                return TYPE_ANY;
            }
            typeStack.pop();
            short_jumps.push_back(getCurrentAddress());
            emitInstruction(token == "SC_AND_BEGIN" ? OP_SC_AND : OP_SC_OR);
        } else if (token == "SC_END") {
            if (short_jumps.empty() || typeStack.empty()) {
                compile_error = true;
                return TYPE_ANY;
            }
            typeStack.pop();
            typeStack.push(TYPE_BOOL);
            emitInstruction(OP_TO_BOOL);
            (*current_output)[short_jumps.back()].arg1 = getCurrentAddress();
            short_jumps.pop_back();
        } else if (token == "null") {
            emitInstruction(OP_PUSH_VALUE, addString("null"), TYPE_NULL);
            typeStack.push(TYPE_NULL);
        } else if (isInteger(token)) {
            int32_t value = token.toInt();
            emitInstruction(OP_PUSH, static_cast<uint32_t>(value));
            typeStack.push(TYPE_INT);
        } else if (isFloat(token)) {
            float fval = token.toFloat();
            uint32_t fbits;
            memcpy(&fbits, &fval, sizeof(float));
            emitInstruction(OP_PUSH_FLOAT, fbits);
            typeStack.push(TYPE_FLOAT);
        } else if (isBool(token)) {
            bool bval = (token == "true");
            emitInstruction(OP_PUSH_BOOL, bval);
            typeStack.push(TYPE_BOOL);
        } else if (isQuotedString(token)) {
            String str;
            if (!xenoDecodeString(token, str)) {
                compile_error = true;
                return TYPE_ANY;
            }
            if (!validateString(str))
                str = "";
            int str_id = addString(str);
            emitInstruction(OP_PUSH_STRING, str_id);
            typeStack.push(TYPE_STRING);
        } else if (token == "UNARY_NOT") {
            if (typeStack.empty()) {
                Serial.println("ERROR: Type stack underflow in UNARY_NOT");
                compile_error = true;
                return TYPE_ANY;
            }
            XenoDataType operand = typeStack.top();
            typeStack.pop();
            if (!isValidUnaryOp(operand, OP_NOT)) {
                Serial.println("ERROR: Invalid operand type for NOT");
                compile_error = true;
                return TYPE_ANY;
            }
            emitInstruction(OP_NOT);
            typeStack.push(TYPE_BOOL);
        } else if (token == "UNARY_NEG") {
            if (typeStack.empty()) {
                Serial.println("ERROR: Type stack underflow in UNARY_NEG");
                compile_error = true;
                return TYPE_ANY;
            }
            XenoDataType operand = typeStack.top();
            typeStack.pop();
            if (!isValidUnaryOp(operand, OP_NEG)) {
                Serial.println("ERROR: Negation requires numeric operand");
                compile_error = true;
                return TYPE_ANY;
            }
            emitInstruction(OP_NEG);
            typeStack.push(operand);
        } else if ([&]() {
                       XenoValue value;
                       return xenoParseNumber(token, value);
                   }()) {
            XenoValue value;
            xenoParseNumber(token, value);
            emitInstruction(OP_PUSH_VALUE, addString(token), value.type);
            typeStack.push(value.type);
        } else if (isValidVariable(token)) {
            auto it = variable_map.find(token);
            if (it == variable_map.end() && token.indexOf('.') > 0) {
                int dot = token.indexOf('.');
                String root = resolveName(token.substring(0, dot));
                auto base = variable_map.find(root);
                if (base != variable_map.end() && (base->second.type == TYPE_OBJECT || base->second.type == TYPE_ANY)) {
                    emitInstruction(OP_LOAD, getVariableIndex(root));
                    int start = dot + 1;
                    while (start < token.length()) {
                        int end = token.indexOf('.', start);
                        if (end < 0)
                            end = token.length();
                        emitInstruction(OP_FIELD_GET, addString(token.substring(start, end)));
                        start = end + 1;
                    }
                    typeStack.push(TYPE_ANY);
                    continue;
                }
            }
            if (it == variable_map.end()) {
                Serial.print("ERROR: Variable '");
                Serial.print(token);
                Serial.println("' used before assignment");
                compile_error = true;
                return TYPE_ANY;
            }
            XenoDataType varType = it->second.type;
            int var_index = getVariableIndex(token);
            emitInstruction(OP_LOAD, var_index);
            typeStack.push(varType);
        } else if (token == "+" || token == "-" || token == "*" || token == "/" || token == "%" || token == "^" ||
                   token == "==" || token == "!=" || token == "<" || token == ">" || token == "<=" || token == ">=" ||
                   token == "&&" || token == "||") {
            if (typeStack.size() < 2) {
                Serial.print("ERROR: Type stack underflow for binary operator ");
                Serial.println(token);
                compile_error = true;
                return TYPE_ANY;
            }
            XenoDataType right = typeStack.top();
            typeStack.pop();
            XenoDataType left = typeStack.top();
            typeStack.pop();

            uint8_t opcode;
            if (token == "+")
                opcode = OP_ADD;
            else if (token == "-")
                opcode = OP_SUB;
            else if (token == "*")
                opcode = OP_MUL;
            else if (token == "/")
                opcode = OP_DIV;
            else if (token == "%")
                opcode = OP_MOD;
            else if (token == "^")
                opcode = OP_POW;
            else if (token == "==")
                opcode = OP_EQ;
            else if (token == "!=")
                opcode = OP_NEQ;
            else if (token == "<")
                opcode = OP_LT;
            else if (token == ">")
                opcode = OP_GT;
            else if (token == "<=")
                opcode = OP_LTE;
            else if (token == ">=")
                opcode = OP_GTE;
            else if (token == "&&")
                opcode = OP_AND;
            else if (token == "||")
                opcode = OP_OR;
            else {
                Serial.print("ERROR: Unknown binary operator ");
                Serial.println(token);
                compile_error = true;
                return TYPE_ANY;
            }

            if (!isValidBinaryOp(left, right, opcode)) {
                Serial.print("ERROR: Type mismatch for operator ");
                Serial.println(token);
                compile_error = true;
                return TYPE_ANY;
            }

            emitInstruction(opcode);

            XenoDataType resultType = getBinaryResultType(left, right, opcode);
            if (resultType == TYPE_ANY && left != TYPE_ANY && right != TYPE_ANY) {
                Serial.print("ERROR: Cannot determine result type for ");
                Serial.println(token);
                compile_error = true;
                return TYPE_ANY;
            }
            typeStack.push(resultType);
        } else {
            bool function_processed = false;
            if (token.startsWith("CALL:")) {
                auto native = native_functions.find(token.substring(5));
                if (native != native_functions.end()) {
                    const auto& function = native->second;
                    if (typeStack.size() < function.parameters.size()) {
                        compile_error = true;
                        return TYPE_ANY;
                    }
                    for (size_t i = function.parameters.size(); i > 0; --i) {
                        if (!xenoMatchesType(function.parameters[i - 1], typeStack.top())) {
                            Serial.println("ERROR: Native function argument type mismatch");
                            compile_error = true;
                            return TYPE_ANY;
                        }
                        typeStack.pop();
                    }
                    emitInstruction(OP_NATIVE_CALL, addString(function.name), function.parameters.size());
                    typeStack.push(function.result_type);
                    function_processed = true;
                }
            }
            // ---- Обработка вызова пользовательской функции ----
            if (!function_processed && token.startsWith("CALL:")) {
                String funcName = token.substring(5);
                auto it = functions.find(funcName);
                if (it == functions.end()) {
                    Serial.print("ERROR: Function '");
                    Serial.print(funcName);
                    Serial.println("' not defined");
                    compile_error = true;
                    return TYPE_ANY;
                }
                const FunctionInfo& funcInfo = it->second;
                if (typeStack.size() < static_cast<size_t>(funcInfo.arity)) {
                    Serial.print("ERROR: Not enough arguments for function '");
                    Serial.print(funcName);
                    Serial.print("' (expected ");
                    Serial.print(funcInfo.arity);
                    Serial.print(", got ");
                    Serial.print(typeStack.size());
                    Serial.println(")");
                    compile_error = true;
                    return TYPE_ANY;
                }
                for (int i = funcInfo.arity; i > 0; --i) {
                    if (!xenoMatchesType(funcInfo.parameter_types[i - 1], typeStack.top())) {
                        compile_error = true;
                        return TYPE_ANY;
                    }
                    typeStack.pop();
                }
                int funcNameIndex = addString(funcName);
                emitInstruction(OP_CALL, funcNameIndex);
                typeStack.push(funcInfo.result_type == TYPE_VOID ? TYPE_NULL : funcInfo.result_type);
            } else if (!function_processed) {
                Serial.print("ERROR: Unknown operator in expression: ");
                Serial.println(token);
                compile_error = true;
                return TYPE_ANY;
            }
        }
    }

    if (typeStack.size() != 1) {
        Serial.println("ERROR: Expression did not produce a value");
        compile_error = true;
        return TYPE_ANY;
    }

    return typeStack.top();
}

// ------------------------------------------------------------------
// Обработчики команд (без изменений, кроме добавления import)
// ------------------------------------------------------------------

void XenoCompiler::handleSetCommand(const String& args, int line_number) {
    int space = args.indexOf(' ');
    if (space < 0) {
        Serial.print("ERROR: Invalid SET command at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    String var_name = args.substring(0, space);
    String expression = args.substring(space + 1);
    XenoDataType declared_type = TYPE_ANY;
    int colon = var_name.indexOf(':');
    if (colon >= 0) {
        String type_name = var_name.substring(colon + 1);
        if (!xenoParseType(type_name, declared_type) || declared_type == TYPE_VOID) {
            compile_error = true;
            return;
        }
        var_name = var_name.substring(0, colon);
    }
    var_name.trim();
    if (var_name.indexOf('.') > 0) {
        int dot = var_name.indexOf('.');
        String root = resolveName(var_name.substring(0, dot));
        auto base = variable_map.find(root);
        if (base != variable_map.end() && (base->second.type == TYPE_OBJECT || base->second.type == TYPE_ANY)) {
            int last = var_name.lastIndexOf('.');
            compileExpression(var_name.substring(0, last));
            compileExpression(expression);
            emitInstruction(OP_FIELD_SET, addString(var_name.substring(last + 1)));
            return;
        }
    }
    if (!inside_function_declaration)
        var_name = qualifyName(var_name);
    expression.trim();

    if (!validateVariableName(var_name)) {
        Serial.print("ERROR: Invalid variable name '");
        Serial.print(var_name);
        Serial.print("' at line ");
        Serial.print(line_number);
        compile_error = true;
        return;
    }

    if (inside_function_declaration && std::find(local_names.begin(), local_names.end(), var_name) == local_names.end())
        is_array.erase(var_name);
    if (is_array.find(var_name) != is_array.end()) {
        Serial.print("ERROR: Use 'array set' for array elements at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    XenoDataType exprType = compileExpressionWithType(expression);
    if (compile_error)
        return;
    if (declared_type != TYPE_ANY) {
        if (!xenoMatchesType(declared_type, exprType)) {
            compile_error = true;
            return;
        }
        emitInstruction(OP_CAST, declared_type);
        exprType = declared_type;
    }

    auto it = variable_map.find(var_name);
    bool var_exists =
        it != variable_map.end() &&
        (!inside_function_declaration || std::find(local_names.begin(), local_names.end(), var_name) != local_names.end());
    if (inside_function_declaration && !var_exists)
        local_names.push_back(var_name);
    XenoDataType varType;
    if (var_exists) {
        varType = it->second.type;
    } else {
        varType = exprType;
    }

    if (var_exists) {
        if (!isCompatibleForAssignment(varType, exprType)) {
            Serial.print("ERROR: Type mismatch in assignment to variable '");
            Serial.print(var_name);
            Serial.print("'. Expected ");
            Serial.print(varType == TYPE_INT ? "INT" : (varType == TYPE_FLOAT ? "FLOAT" : "OTHER"));
            Serial.print(", got ");
            Serial.println(exprType == TYPE_INT ? "INT" : (exprType == TYPE_FLOAT ? "FLOAT" : "OTHER"));
            compile_error = true;
            return;
        }
        if (varType != TYPE_ANY && varType != exprType)
            emitInstruction(OP_CAST, varType);
    } else {
        variable_map[var_name] = createValueFromString("0", varType);
    }

    int var_index = getVariableIndex(var_name);
    emitInstruction(OP_STORE, var_index);
}

void XenoCompiler::handleAnalogWrite(const String& args, int line_number) {
    int space = args.indexOf(' ');
    if (space < 0) {
        Serial.print("ERROR: analogWrite requires pin and value at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    String pinStr = args.substring(0, space);
    String valStr = args.substring(space + 1);
    pinStr.trim();
    valStr.trim();
    if (!isInteger(pinStr)) {
        Serial.print("ERROR: analogWrite pin must be integer at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    long pin_number = pinStr.toInt();
    if (pin_number < 0 || pin_number > 255) {
        Serial.println("ERROR: Pin out of range");
        compile_error = true;
        return;
    }
    uint8_t pin = static_cast<uint8_t>(pin_number);
    if (!security.isPinAllowed(pin)) {
        Serial.print("ERROR: Pin not allowed at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    XenoDataType valType = compileExpressionWithType(valStr);
    if (compile_error)
        return;
    if (!isNumericType(valType)) {
        Serial.print("ERROR: analogWrite value must be numeric at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    emitInstruction(OP_ANALOG_WRITE, pin);
}

void XenoCompiler::handleArrayCommand(const String& args, int line_number) {
    int firstSpace = args.indexOf(' ');
    if (firstSpace < 0) {
        Serial.print("ERROR: Invalid array command at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    String subCmd = args.substring(0, firstSpace);
    subCmd.toLowerCase();
    String rest = args.substring(firstSpace + 1);
    rest.trim();

    if (subCmd == "new") {
        int secondSpace = rest.indexOf(' ');
        if (secondSpace < 0) {
            Serial.print("ERROR: array new requires name and size at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        String var_name = rest.substring(0, secondSpace);
        String sizeStr = rest.substring(secondSpace + 1);
        var_name.trim();
        if (!inside_function_declaration)
            var_name = qualifyName(var_name);
        sizeStr.trim();
        if (!validateVariableName(var_name)) {
            Serial.print("ERROR: Invalid array name at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        if (!isInteger(sizeStr)) {
            Serial.print("ERROR: Array size must be integer at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        int size = sizeStr.toInt();
        if (size < 0 || size > 1024) {
            Serial.print("ERROR: Array size out of range at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        emitInstruction(OP_PUSH, static_cast<uint32_t>(size));
        emitInstruction(OP_ARRAY_NEW);
        int var_index = getVariableIndex(var_name);
        emitInstruction(OP_STORE, var_index);
        if (inside_function_declaration)
            local_names.push_back(var_name);
        is_array[var_name] = true;
        variable_map[var_name] = XenoValue::makeArray(0);
    } else if (subCmd == "set") {
        int first = rest.indexOf(' ');
        if (first < 0) {
            Serial.print("ERROR: array set requires name, index and value at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        String var_name = resolveName(rest.substring(0, first));
        String rest2 = rest.substring(first + 1);
        rest2.trim();
        int second = rest2.indexOf(' ');
        if (second < 0) {
            Serial.print("ERROR: array set requires index and value at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        String indexStr = rest2.substring(0, second);
        String valueStr = rest2.substring(second + 1);
        indexStr.trim();
        valueStr.trim();
        if (!validateVariableName(var_name)) {
            Serial.print("ERROR: Invalid array name at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        if (!isInteger(indexStr)) {
            Serial.print("ERROR: Array index must be integer at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        int index = indexStr.toInt();
        auto it = variable_map.find(var_name);
        if (it == variable_map.end() || it->second.type != TYPE_ARRAY) {
            Serial.print("ERROR: Variable '");
            Serial.print(var_name);
            Serial.println("' is not an array");
            compile_error = true;
            return;
        }
        int var_index = getVariableIndex(var_name);
        emitInstruction(OP_LOAD, var_index);
        emitInstruction(OP_PUSH, static_cast<uint32_t>(index));
        compileExpression(valueStr);
        if (compile_error)
            return;
        emitInstruction(OP_ARRAY_SET);
    } else if (subCmd == "get") {
        Serial.print("ERROR: 'array get' should be used inside expressions, not as a command at line ");
        Serial.println(line_number);
        compile_error = true;
    } else if (subCmd == "len") {
        String var_name = resolveName(rest);
        var_name.trim();
        if (!validateVariableName(var_name)) {
            Serial.print("ERROR: Invalid array name at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        auto it = variable_map.find(var_name);
        if (it == variable_map.end() || it->second.type != TYPE_ARRAY) {
            Serial.print("ERROR: Variable '");
            Serial.print(var_name);
            Serial.println("' is not an array");
            compile_error = true;
            return;
        }
        int var_index = getVariableIndex(var_name);
        emitInstruction(OP_LOAD, var_index);
        emitInstruction(OP_ARRAY_LEN);
    } else {
        Serial.print("ERROR: Unknown array subcommand at line ");
        Serial.println(line_number);
        compile_error = true;
    }
}

void XenoCompiler::handleAnalogRead(const String& args, int line_number) {
    String pinStr = args;
    pinStr.trim();
    if (!isInteger(pinStr)) {
        Serial.print("ERROR: analogRead requires pin number at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    long pin_number = pinStr.toInt();
    if (pin_number < 0 || pin_number > 255) {
        Serial.println("ERROR: Pin out of range");
        compile_error = true;
        return;
    }
    uint8_t pin = static_cast<uint8_t>(pin_number);
    if (!security.isPinAllowed(pin)) {
        Serial.print("ERROR: Pin not allowed at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    emitInstruction(OP_ANALOG_READ, pin);
}

void XenoCompiler::handleDigitalRead(const String& args, int line_number) {
    String pinStr = args;
    pinStr.trim();
    if (!isInteger(pinStr)) {
        Serial.print("ERROR: digitalRead requires pin number at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    long pin_number = pinStr.toInt();
    if (pin_number < 0 || pin_number > 255) {
        Serial.println("ERROR: Pin out of range");
        compile_error = true;
        return;
    }
    uint8_t pin = static_cast<uint8_t>(pin_number);
    if (!security.isPinAllowed(pin)) {
        Serial.print("ERROR: Pin not allowed at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }
    emitInstruction(OP_DIGITAL_READ, pin);
}

// ------------------------------------------------------------------
// Остальные методы (validateString, etc.) без изменений
// ------------------------------------------------------------------

bool XenoCompiler::validateString(const String& str) {
    if (str.length() > security_config.getMaxStringLength()) {
        compile_error = true;
        Serial.println("ERROR: String too long");
        return false;
    }
    return true;
}

bool XenoCompiler::validateVariableName(const String& name) {
    if (isBool(name)) {
        Serial.println("ERROR: Reserved variable name");
        compile_error = true;
        return false;
    }
    if (name.length() > security_config.getMaxVariableNameLength()) {
        Serial.println("ERROR: Variable name too long");
        return false;
    }
    if (!isValidVariable(name)) {
        Serial.println("ERROR: Invalid variable name");
        return false;
    }
    return true;
}

String XenoCompiler::cleanLine(const String& line) {
    String cleaned = line;
    bool quoted = false;
    for (size_t i = 0; i < cleaned.length(); ++i) {
        if (quoted && cleaned[i] == '\\' && i + 1 < cleaned.length()) {
            ++i;
            continue;
        }
        if (cleaned[i] == '"')
            quoted = !quoted;
        if (!quoted && cleaned[i] == '/' && i + 1 < cleaned.length() && cleaned[i + 1] == '/') {
            cleaned = cleaned.substring(0, i);
            break;
        }
        if (!quoted && cleaned[i] == '\t')
            cleaned[i] = ' ';
    }
    cleaned.trim();
    return cleaned;
}

int XenoCompiler::addString(const String& str) {
    if (!validateString(str)) {
        return 0;
    }

    for (int i = string_table.size() - 1; i >= 0; --i) {
        if (string_table[i] == str)
            return i;
    }

    if (string_table.size() >= 65535) {
        Serial.println("ERROR: String table overflow");
        return 0;
    }

    string_table.push_back(str);
    return string_table.size() - 1;
}

int XenoCompiler::getVariableIndex(const String& var_name) {
    return validateVariableName(var_name) ? addString(var_name) : 0;
}

bool XenoCompiler::isInteger(const String& str) {
    if (str.isEmpty() || str.length() > 16)
        return false;

    const char* cstr = str.c_str();
    size_t start = 0;
    if (cstr[0] == '-')
        start = 1;
    if (start == str.length())
        return false;

    for (size_t i = start; i < str.length(); ++i) {
        if (!isdigit(cstr[i]))
            return false;
    }

    int64_t value = 0;
    for (size_t i = start; i < str.length(); ++i) {
        value = value * 10 + (str[i] - '0');
        if (value > (start ? 2147483648LL : 2147483647LL))
            return false;
    }
    return true;
}

bool XenoCompiler::isFloat(const String& str) {
    if (str.isEmpty() || str.length() > 32)
        return false;

    const char* cstr = str.c_str();
    bool has_decimal = false;
    bool has_digit = false;
    size_t start = 0;

    if (cstr[0] == '-')
        start = 1;
    if (start == str.length())
        return false;

    for (size_t i = start; i < str.length(); ++i) {
        if (cstr[i] == '.') {
            if (has_decimal)
                return false;
            has_decimal = true;
        } else if (!isdigit(cstr[i])) {
            return false;
        } else {
            has_digit = true;
        }
    }
    return has_decimal && has_digit;
}

bool XenoCompiler::isBool(const String& str) {
    return str == "true" || str == "false";
}

bool XenoCompiler::isQuotedString(const String& str) {
    return str.length() >= 2 && str[0] == '"' && str[str.length() - 1] == '"';
}

bool XenoCompiler::isValidVariable(const String& str) {
    if (str.isEmpty() || str.length() > security_config.getMaxVariableNameLength())
        return false;

    const char first = str[0];
    if (!isalpha(first) && first != '_')
        return false;

    for (size_t i = 1; i < str.length(); ++i) {
        const char c = str[i];
        if (c == '.') {
            if (i + 1 >= str.length() || !(isalpha(str[i + 1]) || str[i + 1] == '_'))
                return false;
        } else if (!isalnum(c) && c != '_')
            return false;
    }
    return true;
}

bool XenoCompiler::isComparisonOperator(const String& str) {
    return str == "==" || str == "!=" || str == "<" || str == ">" || str == "<=" || str == ">=";
}

int XenoCompiler::getPrecedence(const String& op) {
    if (op == "||")
        return 1;
    if (op == "&&")
        return 2;
    if (isComparisonOperator(op))
        return 3;
    if (op == "+" || op == "-")
        return 4;
    if (op == "*" || op == "/" || op == "%")
        return 5;
    if (op == "^")
        return 6;
    return 0;
}

bool XenoCompiler::isRightAssociative(const String& op) {
    return op == "^";
}

// Precedence parser: validates each call and emits postfix operations.
std::vector<String> XenoCompiler::infixToPostfix(const std::vector<String>& tokens) {
    std::vector<String> output;
    size_t pos = 0;
    std::function<void(int, unsigned)> parse;
    auto fail = [&]() {
        Serial.println("ERROR: Invalid expression or function arguments");
        compile_error = true;
    };
    parse = [&](int minimum, unsigned depth) {
        if (compile_error)
            return;
        if (pos >= tokens.size() || depth > security_config.getMaxExpressionDepth()) {
            fail();
            return;
        }
        String token = tokens[pos++];
        if (isValidVariable(token) && !isBool(token))
            token = resolveName(token);
        if (token == "-" && pos < tokens.size() && [&]() {
                XenoValue v;
                return xenoParseNumber("-" + tokens[pos], v);
            }()) {
            output.push_back("-" + tokens[pos++]);
        } else if (token == "-" || token == "!") {
            parse(7, depth + 1);
            output.push_back(token == "-" ? "UNARY_NEG" : "UNARY_NOT");
        } else if (token == "(") {
            parse(1, depth + 1);
            if (pos >= tokens.size() || tokens[pos++] != ")") {
                fail();
                return;
            }
        } else if (isValidVariable(token) && pos < tokens.size() && tokens[pos] == "(") {
            ++pos;
            int arity = -1;
            auto it = functions.find(token);
            if (it != functions.end())
                arity = it->second.arity;
            auto native = native_functions.find(token);
            if (native != native_functions.end())
                arity = native->second.parameters.size();
            int count = 0;
            if (pos < tokens.size() && tokens[pos] != ")") {
                do {
                    if (count)
                        ++pos;
                    parse(1, depth + 1);
                    ++count;
                } while (!compile_error && pos < tokens.size() && tokens[pos] == ",");
            }
            if (compile_error || pos >= tokens.size() || tokens[pos++] != ")" || count != arity) {
                fail();
                return;
            }
            output.push_back("CALL:" + token);
        } else if (isInteger(token) || isFloat(token) || isBool(token) || isQuotedString(token) || isValidVariable(token) ||
                   [&]() {
                       XenoValue v;
                       return xenoParseNumber(token, v);
                   }()) {
            output.push_back(token);
        } else {
            fail();
            return;
        }
        while (!compile_error && pos < tokens.size()) {
            String op = tokens[pos];
            int precedence = getPrecedence(op);
            if (precedence < minimum)
                break;
            ++pos;
            if (op == "&&" || op == "||")
                output.push_back(op == "&&" ? "SC_AND_BEGIN" : "SC_OR_BEGIN");
            parse(precedence + (isRightAssociative(op) ? 0 : 1), depth + 1);
            output.push_back((op == "&&" || op == "||") ? "SC_END" : op);
        }
    };
    if (tokens.size() > 100)
        fail();
    else
        parse(1, 0);
    if (pos != tokens.size())
        fail();
    return output;
}

std::vector<String> XenoCompiler::tokenizeExpression(const String& expr) {
    std::vector<String> tokens;
    String currentToken;
    bool inQuotes = false;
    tokens.reserve(expr.length() / 2);

    if (expr.length() > 1024) {
        Serial.println("ERROR: Expression too long");
        return tokens;
    }

    for (size_t i = 0; i < expr.length(); ++i) {
        char c = expr[i];

        if (inQuotes && c == '\\') {
            currentToken += c;
            if (i + 1 >= expr.length()) {
                compile_error = true;
                break;
            }
            currentToken += expr[++i];
            continue;
        }
        if (c == '"') {
            if (inQuotes) {
                currentToken += c;
                tokens.push_back(currentToken);
                currentToken = "";
                inQuotes = false;
            } else {
                if (!currentToken.isEmpty()) {
                    tokens.push_back(currentToken);
                    currentToken = "";
                }
                inQuotes = true;
                currentToken += c;
            }
            continue;
        }

        if (inQuotes) {
            currentToken += c;
            continue;
        }

        if (isspace(c)) {
            if (!currentToken.isEmpty()) {
                tokens.push_back(currentToken);
                currentToken = "";
            }
            continue;
        }

        if (i + 1 < expr.length()) {
            String twoChar = expr.substring(i, i + 2);
            if (twoChar == "==" || twoChar == "!=" || twoChar == "<=" || twoChar == ">=" || twoChar == "&&" || twoChar == "||") {
                if (!currentToken.isEmpty()) {
                    tokens.push_back(currentToken);
                    currentToken = "";
                }
                tokens.push_back(twoChar);
                ++i;
                continue;
            }
        }

        if ((c == '+' || c == '-') && !currentToken.isEmpty() &&
            (isdigit(static_cast<unsigned char>(currentToken[0])) || currentToken[0] == '.') &&
            (currentToken.endsWith("e") || currentToken.endsWith("E"))) {
            currentToken += c;
            continue;
        }
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == '^' || c == '<' || c == '>' || c == '(' ||
            c == ')' || c == '!' || c == '[' || c == ']' || c == ',') {
            if (!currentToken.isEmpty()) {
                tokens.push_back(currentToken);
                currentToken = "";
            }
            tokens.push_back(String(c));
        } else {
            currentToken += c;
        }
    }

    if (inQuotes) {
        Serial.println("ERROR: Unterminated string");
        compile_error = true;
    }
    if (!currentToken.isEmpty()) {
        tokens.push_back(currentToken);
    }

    return tokens;
}

// ------------------------------------------------------------------
// Парсинг функций (без изменений)
// ------------------------------------------------------------------

void XenoCompiler::parseFunctionDeclaration(const String& args, int line_number) {
    int openParen = args.indexOf('(');
    int closeParen = args.lastIndexOf(')');
    XenoDataType return_type = TYPE_ANY;
    String tail = closeParen < 0 ? "" : args.substring(closeParen + 1);
    tail.trim();
    if (!tail.isEmpty()) {
        if (!tail.startsWith(":")) {
            compile_error = true;
            return;
        }
        tail = tail.substring(1);
        tail.trim();
        if (!xenoParseType(tail, return_type)) {
            compile_error = true;
            return;
        }
    }
    if (openParen <= 0 || closeParen <= openParen) {
        Serial.print("ERROR: Invalid function declaration at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    String funcName = args.substring(0, openParen);
    funcName.trim();
    funcName = qualifyName(funcName);
    if (!validateVariableName(funcName)) {
        Serial.print("ERROR: Invalid function name '");
        Serial.print(funcName);
        Serial.print("' at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    if (functions.find(funcName) != functions.end() && (collecting_signatures || functions[funcName].address != -1)) {
        Serial.print("ERROR: Function '");
        Serial.print(funcName);
        Serial.print("' already defined at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    if (native_functions.find(funcName) != native_functions.end()) {
        Serial.println("ERROR: Function name conflicts with imported library");
        compile_error = true;
        return;
    }
    String paramsStr = args.substring(openParen + 1, closeParen);
    paramsStr.trim();
    std::vector<String> parameters;
    std::vector<XenoDataType> parameter_types;
    if (paramsStr.endsWith(",")) {
        Serial.println("ERROR: Empty parameter");
        compile_error = true;
        return;
    }
    if (!paramsStr.isEmpty()) {
        int start = 0;
        while (start < paramsStr.length()) {
            int comma = paramsStr.indexOf(',', start);
            String param;
            if (comma >= 0) {
                param = paramsStr.substring(start, comma);
                start = comma + 1;
            } else {
                param = paramsStr.substring(start);
                start = paramsStr.length();
            }
            param.trim();
            XenoDataType parameter_type = TYPE_ANY;
            int colon = param.indexOf(':');
            if (colon >= 0) {
                String type_name = param.substring(colon + 1);
                type_name.trim();
                if (!xenoParseType(type_name, parameter_type) || parameter_type == TYPE_VOID) {
                    compile_error = true;
                    return;
                }
                param = param.substring(0, colon);
                param.trim();
            }
            if (param.isEmpty()) {
                Serial.println("ERROR: Empty parameter");
                compile_error = true;
                return;
            }
            if (!param.isEmpty()) {
                if (!validateVariableName(param)) {
                    Serial.print("ERROR: Invalid parameter name '");
                    Serial.print(param);
                    Serial.print("' at line ");
                    Serial.println(line_number);
                    compile_error = true;
                    return;
                }
                for (const String& p : parameters) {
                    if (p == param) {
                        Serial.print("ERROR: Duplicate parameter name '");
                        Serial.print(param);
                        Serial.print("' at line ");
                        Serial.println(line_number);
                        compile_error = true;
                        return;
                    }
                }
                parameters.push_back(param);
                parameter_types.push_back(parameter_type);
            }
        }
    }

    FunctionInfo funcInfo;
    funcInfo.name = funcName;
    funcInfo.parameters = parameters;
    funcInfo.parameter_types = parameter_types;
    funcInfo.result_type = return_type;
    funcInfo.arity = parameters.size();
    funcInfo.address = collecting_signatures ? -1 : -2;

    functions[funcName] = funcInfo;
    if (collecting_signatures)
        return;

    inside_function_declaration = true;
    pending_function = funcInfo;
    current_function_code.clear();
    current_output = &current_function_code;

    saved_variables = variable_map;
    saved_arrays = is_array;
    function_param_names = parameters;
    local_names = parameters;
    for (const String& param : parameters) {
        is_array.erase(param);
        variable_map[param] = XenoValue();
        variable_map[param].type = parameter_types[&param - parameters.data()];
    }
}

// ------------------------------------------------------------------
// Главный метод компиляции строки (добавлен import)
// ------------------------------------------------------------------

void XenoCompiler::compileLine(const String& line, int line_number) {
    String cleanedLine = cleanLine(line);
    if (cleanedLine.isEmpty())
        return;

    if (cleanedLine.length() > 512) {
        Serial.print("ERROR: Line too long at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    int firstSpace = cleanedLine.indexOf(' ');
    String command = (firstSpace > 0) ? cleanedLine.substring(0, firstSpace) : cleanedLine;
    String args = (firstSpace > 0) ? cleanedLine.substring(firstSpace + 1) : "";
    args.trim();
    command.toLowerCase();

    if (expanding_imports) {
        if (command == "namespace") {
            if (!validateVariableName(args)) {
                compile_error = true;
                return;
            }
            namespaces.push_back(args);
        } else if (command == "endnamespace") {
            if (namespaces.empty()) {
                compile_error = true;
                return;
            }
            namespaces.pop_back();
        }
        if (command == "import")
            handleImport(args, line_number);
        else
            expanded_source += cleanedLine + "\n";
        return;
    }
    if ((command == "endfunc" || command == "endif" || command == "endwhile" || command == "endfor") && !args.isEmpty()) {
        Serial.println("ERROR: Unexpected arguments after block terminator");
        compile_error = true;
        return;
    }
    if (command == "namespace" || command == "endnamespace") {
        if (inside_function_declaration || !block_stack.empty()) {
            compile_error = true;
            return;
        }
        if (command == "namespace") {
            if (!validateVariableName(args)) {
                compile_error = true;
                return;
            }
            namespaces.push_back(args);
        } else {
            if (!args.isEmpty() || namespaces.empty()) {
                compile_error = true;
                return;
            }
            namespaces.pop_back();
        }
        return;
    }
    // ---- Обработка import ----
    if (command == "import") {
        handleImport(args, line_number);
        return;
    }

    // ---- Если мы внутри функции, обрабатываем только endfunc и return ----
    if (inside_function_declaration) {
        if (command == "endfunc") {
            if (!if_chain_stack.empty() || !loop_stack.empty() || !while_stack.empty()) {
                Serial.println("ERROR: Unclosed block in function");
                compile_error = true;
                return;
            }
            emitInstruction(OP_RETURN, 0);
            inside_function_declaration = false;

            int offset = function_code.size();
            for (auto& instr : current_function_code) {
                if (instr.opcode == OP_JUMP || instr.opcode == OP_JUMP_IF || instr.opcode == OP_SC_AND ||
                    instr.opcode == OP_SC_OR)
                    instr.arg1 += offset;
            }
            function_code.insert(function_code.end(), current_function_code.begin(), current_function_code.end());
            auto it = functions.find(pending_function.name);
            if (it != functions.end()) {
                it->second.address = offset;
            }
            current_output = &bytecode;

            variable_map = saved_variables;
            is_array = saved_arrays;
            function_param_names.clear();

            return;
        } else if (command == "return") {
            if (!args.isEmpty()) {
                XenoDataType result_type = compileExpressionWithType(args);
                if (compile_error || pending_function.result_type == TYPE_VOID ||
                    !xenoMatchesType(pending_function.result_type, result_type)) {
                    compile_error = true;
                    return;
                }
            }
            emitInstruction(OP_RETURN, args.isEmpty() ? 0 : 1);
            return;
        } else {
            // Обычная команда внутри функции
        }
    }

    if (command == "else" || command == "endif" || command == "endfor" || command == "endwhile") {
        String expected = (command == "else" || command == "endif") ? "if" : (command == "endfor" ? "for" : "while");
        if (block_stack.empty() || block_stack.back() != expected) {
            Serial.println("ERROR: Mismatched control block");
            compile_error = true;
            return;
        }
        if (command != "else")
            block_stack.pop_back();
    }
    if (command == "endfunc" || (command == "func" && inside_function_declaration)) {
        Serial.println("ERROR: Invalid function boundary");
        compile_error = true;
        return;
    }
    // ---- Обработка FUNC (вне функции) ----
    if (command == "func" && !inside_function_declaration) {
        if (!if_chain_stack.empty() || !loop_stack.empty() || !while_stack.empty()) {
            Serial.println("ERROR: Function declaration inside control block");
            compile_error = true;
            return;
        }
        args.trim();
        parseFunctionDeclaration(args, line_number);
        return;
    }

    // ---- Обработка RETURN (вне функции) - ошибка ----
    if (command == "return" && !inside_function_declaration) {
        Serial.print("ERROR: RETURN outside function at line ");
        Serial.println(line_number);
        compile_error = true;
        return;
    }

    // ---- Остальные команды ----
    bool simple_command_found = false;
    for (size_t i = 0; i < simple_commands_count; i++) {
        if (command == simple_commands[i].name) {
            if (!args.isEmpty()) {
                Serial.println("ERROR: Unexpected command arguments");
                compile_error = true;
                return;
            }
            emitInstruction(simple_commands[i].opcode, simple_commands[i].opcode == OP_HALT ? 1 : 0);
            simple_command_found = true;
            break;
        }
    }

    if (simple_command_found) {
        return;
    }

    if (command == "array") {
        handleArrayCommand(args, line_number);
        return;
    }
    if (command == "analogread") {
        handleAnalogRead(args, line_number);
        return;
    }
    if (command == "analogwrite") {
        handleAnalogWrite(args, line_number);
        return;
    }
    if (command == "digitalread") {
        handleDigitalRead(args, line_number);
        return;
    }

    if (command == "print") {
        if (args.startsWith("= ")) {
            compileExpression(args.substring(2));
            emitInstruction(OP_PRINT_NUM);
            return;
        }
        String text = args;
        String var_name = resolveName(extractVariableName(text));
        if (!var_name.isEmpty()) {
            if (isValidVariable(var_name)) {
                compileExpression(var_name);
                emitInstruction(OP_PRINT_NUM);
            } else {
                Serial.print("ERROR: Invalid variable name in print at line ");
                Serial.println(line_number);
                compile_error = true;
            }
        } else {
            if (text.startsWith("\"") && text.endsWith("\"")) {
                String decoded;
                if (!xenoDecodeString(text, decoded)) {
                    compile_error = true;
                    return;
                }
                text = decoded;
            }
            if (!validateString(text)) {
                text = "";
            }
            int str_id = addString(text);
            emitInstruction(OP_PRINT, str_id);
        }
    } else if (command == "led") {
        int spaceIndex = args.indexOf(' ');
        if (spaceIndex > 0) {
            String pin_str = args.substring(0, spaceIndex);
            String state_str = args.substring(spaceIndex + 1);
            state_str.trim();
            state_str.toLowerCase();

            if (!isInteger(pin_str)) {
                Serial.println("ERROR: Invalid LED pin");
                compile_error = true;
                return;
            }
            int pin = pin_str.toInt();
            if (pin < 0 || pin > 255) {
                Serial.print("ERROR: Invalid pin number at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }

            if (state_str == "on" || state_str == "1" || state_str == "true") {
                emitInstruction(OP_LED_ON, pin);
            } else if (state_str == "off" || state_str == "0" || state_str == "false") {
                emitInstruction(OP_LED_OFF, pin);
            } else {
                Serial.print("WARNING: Unknown LED state at line ");
                Serial.println(line_number);
            }
        } else {
            Serial.print("WARNING: Invalid LED command at line ");
            Serial.println(line_number);
        }
    } else if (command == "delay") {
        if (!isInteger(args)) {
            Serial.println("ERROR: Invalid delay");
            compile_error = true;
            return;
        }
        int delay_time = args.toInt();
        if (delay_time < 0 || delay_time > 60000) {
            Serial.print("WARNING: Delay time out of range at line ");
            Serial.println(line_number);
            delay_time = min(max(delay_time, 0), 60000);
        }
        emitInstruction(OP_DELAY, delay_time);
    } else if (command == "push") {
        compileExpression(args);
        return;
    } else if (command == "input") {
        String var_name = inside_function_declaration ? args : qualifyName(args);
        if (!validateVariableName(var_name)) {
            Serial.print("ERROR: Invalid variable name for input at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        if (inside_function_declaration)
            local_names.push_back(var_name);
        variable_map[var_name] = XenoValue();
        variable_map[var_name].type = TYPE_ANY;
        int var_index = getVariableIndex(var_name);
        emitInstruction(OP_INPUT, var_index);
    } else if (command == "set") {
        handleSetCommand(args, line_number);
    } else if (command == "if") {
        block_stack.push_back("if");
        if (if_chain_stack.size() >= security_config.getMaxIfDepth()) {
            Serial.print("ERROR: IF nesting too deep at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }

        int thenPos = args.indexOf(" then");
        if (thenPos > 0 && thenPos + 5 == args.length()) {
            String condition = args.substring(0, thenPos);
            compileExpression(condition);

            int jump_addr = getCurrentAddress();
            emitInstruction(OP_JUMP_IF, 0);
            IfContext ctx;
            ctx.if_jumps.push_back(jump_addr);
            if_chain_stack.push_back(ctx);
        } else {
            Serial.print("ERROR: Invalid IF command at line ");
            Serial.println(line_number);
            compile_error = true;
        }
    } else if (command == "else") {
        if (if_chain_stack.empty()) {
            Serial.print("ERROR: ELSE without IF at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }

        String trimmedArgs = args;
        trimmedArgs.trim();
        if (trimmedArgs.startsWith("if")) {
            int jump_else = getCurrentAddress();
            emitInstruction(OP_JUMP, 0);
            IfContext& ctx = if_chain_stack.back();
            if (!ctx.if_jumps.empty()) {
                int last_if = ctx.if_jumps.back();
                (*current_output)[last_if].arg1 = getCurrentAddress();
                ctx.if_jumps.pop_back();
            } else {
                Serial.print("ERROR: No if jump to fix at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }
            ctx.else_jumps.push_back(jump_else);
            String rest = trimmedArgs.substring(2);
            rest.trim();
            int thenPos = rest.indexOf(" then");
            if (thenPos > 0 && thenPos + 5 == rest.length()) {
                String condition = rest.substring(0, thenPos);
                compileExpression(condition);
                int jump_addr = getCurrentAddress();
                emitInstruction(OP_JUMP_IF, 0);
                ctx.if_jumps.push_back(jump_addr);
            } else {
                Serial.print("ERROR: Invalid ELSE IF command at line ");
                Serial.println(line_number);
                compile_error = true;
            }
        } else {
            if (!trimmedArgs.isEmpty()) {
                Serial.println("ERROR: Unexpected ELSE arguments");
                compile_error = true;
                return;
            }
            int jump_else = getCurrentAddress();
            emitInstruction(OP_JUMP, 0);
            IfContext& ctx = if_chain_stack.back();
            if (!ctx.if_jumps.empty()) {
                int last_if = ctx.if_jumps.back();
                (*current_output)[last_if].arg1 = getCurrentAddress();
                ctx.if_jumps.pop_back();
            } else {
                Serial.print("ERROR: No if jump to fix at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }
            ctx.else_jumps.push_back(jump_else);
        }
    } else if (command == "endif") {
        if (if_chain_stack.empty()) {
            Serial.print("ERROR: ENDIF without IF at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }
        IfContext ctx = if_chain_stack.back();
        if_chain_stack.pop_back();
        int end_addr = getCurrentAddress();
        for (int addr : ctx.if_jumps) {
            if (addr < current_output->size()) {
                (*current_output)[addr].arg1 = end_addr;
            }
        }
        for (int addr : ctx.else_jumps) {
            if (addr < current_output->size()) {
                (*current_output)[addr].arg1 = end_addr;
            }
        }
    } else if (command == "while") {
        control_loops.push_back(ControlLoop());
        block_stack.push_back("while");
        if (control_loops.size() > security_config.getMaxLoopDepth()) {
            Serial.print("ERROR: While loop nesting too deep at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }

        int loop_start = getCurrentAddress();
        compileExpression(args);
        if (compile_error)
            return;

        int jump_if_addr = getCurrentAddress();
        emitInstruction(OP_JUMP_IF, 0);

        LoopInfo info;
        info.start_address = loop_start;
        info.condition_address = jump_if_addr;
        while_stack.push_back(info);
    } else if (command == "endwhile") {
        if (while_stack.empty()) {
            Serial.print("ERROR: ENDWHILE without WHILE at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }

        LoopInfo info = while_stack.back();
        while_stack.pop_back();

        for (int jump : control_loops.back().continues)
            (*current_output)[jump].arg1 = info.start_address;
        emitInstruction(OP_JUMP, info.start_address);
        for (int jump : control_loops.back().breaks)
            (*current_output)[jump].arg1 = getCurrentAddress();
        control_loops.pop_back();

        int end_addr = getCurrentAddress();
        if (info.condition_address < current_output->size()) {
            (*current_output)[info.condition_address].arg1 = end_addr;
        } else {
            Serial.print("ERROR: Invalid condition address in ENDWHILE at line ");
            Serial.println(line_number);
            compile_error = true;
        }
    } else if (command == "for") {
        control_loops.push_back(ControlLoop());
        block_stack.push_back("for");
        if (control_loops.size() > security_config.getMaxLoopDepth()) {
            Serial.print("ERROR: Loop nesting too deep at line ");
            Serial.println(line_number);
            compile_error = true;
            return;
        }

        int equalsPos = args.indexOf('=');
        int toPos = args.indexOf(" to ");

        if (equalsPos > 0 && toPos > equalsPos) {
            String var_name = args.substring(0, equalsPos);
            var_name.trim();

            if (!validateVariableName(var_name)) {
                Serial.print("ERROR: Invalid variable name in FOR at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }

            String start_expr = args.substring(equalsPos + 1, toPos);
            start_expr.trim();
            String end_expr = args.substring(toPos + 4);
            end_expr.trim();

            size_t validation_start = current_output->size();
            XenoDataType startType = compileExpressionWithType(start_expr);
            if (compile_error)
                return;
            if (!isNumericType(startType)) {
                Serial.print("ERROR: FOR start value must be numeric at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }
            XenoDataType endType = compileExpressionWithType(end_expr);
            if (compile_error)
                return;
            if (!isNumericType(endType)) {
                Serial.print("ERROR: FOR end value must be numeric at line ");
                Serial.println(line_number);
                compile_error = true;
                return;
            }

            current_output->resize(validation_start);
            if (inside_function_declaration)
                local_names.push_back(var_name);
            variable_map[var_name] = createValueFromString("0", startType);
            int var_index = getVariableIndex(var_name);
            compileExpression(start_expr);
            emitInstruction(OP_STORE, var_index);

            int loop_start = getCurrentAddress();
            emitInstruction(OP_LOAD, var_index);
            compileExpression(end_expr);
            emitInstruction(OP_LTE);

            int condition_jump = getCurrentAddress();
            emitInstruction(OP_JUMP_IF, 0);

            LoopInfo loop_info;
            loop_info.var_name = var_name;
            loop_info.start_address = loop_start;
            loop_info.condition_address = condition_jump;
            loop_info.end_jump_address = getCurrentAddress();
            loop_stack.push_back(loop_info);
        } else {
            Serial.print("ERROR: Invalid FOR command at line ");
            Serial.println(line_number);
            compile_error = true;
        }
    } else if (command == "endfor") {
        if (!loop_stack.empty()) {
            LoopInfo loop_info = loop_stack.back();
            loop_stack.pop_back();

            for (int jump : control_loops.back().continues)
                (*current_output)[jump].arg1 = getCurrentAddress();
            emitInstruction(OP_LOAD, getVariableIndex(loop_info.var_name));
            auto var_it = variable_map.find(loop_info.var_name);
            if (var_it != variable_map.end() && var_it->second.type == TYPE_FLOAT) {
                float increment = 1.0f;
                uint32_t increment_bits;
                memcpy(&increment_bits, &increment, sizeof(float));
                emitInstruction(OP_PUSH_FLOAT, increment_bits);
            } else {
                emitInstruction(OP_PUSH, 1);
            }
            emitInstruction(OP_ADD);
            emitInstruction(OP_STORE, getVariableIndex(loop_info.var_name));
            emitInstruction(OP_JUMP, loop_info.start_address);
            for (int jump : control_loops.back().breaks)
                (*current_output)[jump].arg1 = getCurrentAddress();
            control_loops.pop_back();

            if (loop_info.condition_address < current_output->size()) {
                (*current_output)[loop_info.condition_address].arg1 = getCurrentAddress();
            }
        } else {
            Serial.print("ERROR: ENDFOR without FOR at line ");
            Serial.println(line_number);
            compile_error = true;
        }
    } else if (command == "break" || command == "continue") {
        if (control_loops.empty() || !args.isEmpty()) {
            compile_error = true;
            return;
        }
        auto& jumps = command == "break" ? control_loops.back().breaks : control_loops.back().continues;
        jumps.push_back(getCurrentAddress());
        emitInstruction(OP_JUMP);
    } else if (cleanedLine.indexOf('(') > 0 && cleanedLine.endsWith(")")) {
        compileExpression(cleanedLine);
        if (!compile_error)
            emitInstruction(OP_POP);
    } else {
        compile_error = true;
        Serial.print("ERROR: Unknown command at line ");
        Serial.print(line_number);
        Serial.print(": ");
        Serial.println(command);
    }
}

XenoDataType XenoCompiler::determineValueType(const String& value) {
    if (isQuotedString(value))
        return TYPE_STRING;
    if (isFloat(value))
        return TYPE_FLOAT;
    if (isInteger(value))
        return TYPE_INT;
    if (isBool(value))
        return TYPE_BOOL;
    if (isValidVariable(value)) {
        auto it = variable_map.find(value);
        if (it != variable_map.end()) {
            return it->second.type;
        }
        if (is_array.find(value) != is_array.end()) {
            return TYPE_ARRAY;
        }
        return TYPE_INT;
    }
    return TYPE_INT;
}

XenoValue XenoCompiler::createValueFromString(const String& str, XenoDataType type) {
    XenoValue value;
    value.type = type;

    switch (type) {
        case TYPE_INT:
            value.int_val = str.toInt();
            break;
        case TYPE_FLOAT:
            value.float_val = str.toFloat();
            break;
        case TYPE_STRING:
            value.string_index = addString(str.substring(1, str.length() - 1));
            break;
        case TYPE_BOOL:
            value.bool_val = (str == "true");
            break;
        case TYPE_ARRAY:
            break;
    }
    return value;
}

void XenoCompiler::emitInstruction(uint8_t opcode, uint32_t arg1, uint16_t arg2) {
    if (current_output == nullptr) {
        current_output = &bytecode;
    }
    if (current_output->size() >= 65535) {
        Serial.println("ERROR: Program too large");
        compile_error = true;
        return;
    }
    current_output->emplace_back(opcode, arg1, arg2);
}

int XenoCompiler::getCurrentAddress() {
    return current_output ? current_output->size() : 0;
}

String XenoCompiler::extractVariableName(const String& text) {
    return text.startsWith("$") ? text.substring(1) : "";
}

const std::vector<XenoInstruction>& XenoCompiler::getBytecode() const {
    return bytecode;
}
const std::vector<String>& XenoCompiler::getStringTable() const {
    return string_table;
}

void XenoCompiler::printCompiledCode() {
    Debugger::disassemble(bytecode, string_table, "Compiled Xeno Program", true);
}
