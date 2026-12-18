// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#ifndef SRC_XENO_RUNTIME_XENO_PERIPHERALS_H_
#define SRC_XENO_RUNTIME_XENO_PERIPHERALS_H_
#include <memory>
#include <vector>

#include "../libraries/xeno_library.h"

// Injectable transport boundary: production uses ESP32 drivers, host tests use a fake.
class XenoPeripherals {
 public:
    virtual ~XenoPeripherals() = default;
    virtual bool call(const String& bus, const String& operation, XenoNativeContext& context, const std::vector<XenoValue>& args,
                      XenoValue& result, String& error) = 0;
    virtual void reset() = 0;
    virtual size_t memoryUsage() const = 0;
};
std::unique_ptr<XenoPeripherals> xenoESP32Peripherals();
XenoLibrary xenoUARTLibrary();
XenoLibrary xenoI2CLibrary();
XenoLibrary xenoSPILibrary();
XenoLibrary xenoADCLibrary();
XenoLibrary xenoPWMLibrary();
#endif
