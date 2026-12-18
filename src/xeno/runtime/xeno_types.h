// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0
#ifndef SRC_XENO_RUNTIME_XENO_TYPES_H_
#define SRC_XENO_RUNTIME_XENO_TYPES_H_
#include "../xeno_common.h"
bool xenoDecodeString(const String& quoted, String& value);
bool xenoNumeric(XenoDataType type);
bool xenoWide(XenoDataType type);
const char* xenoTypeName(XenoDataType type);
bool xenoParseType(const String& name, XenoDataType& type);
bool xenoParseNumber(const String& text, XenoValue& value);
String xenoNumberString(const XenoValue& value);
bool xenoCast(const XenoValue& input, XenoDataType target, XenoValue& result, String& error);
bool xenoNumericOp(const XenoValue& a, const XenoValue& b, uint8_t op, XenoValue& result, String& error);
#endif
