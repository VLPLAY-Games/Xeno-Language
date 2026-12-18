// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include "xeno_library.h"

#include <vector>

#include "../runtime/xeno_peripherals.h"

bool xenoMatchesType(XenoDataType expected, XenoDataType actual) {
    return expected == TYPE_ANY || actual == TYPE_ANY || expected == actual || (expected == TYPE_FLOAT && actual == TYPE_INT);
}

std::vector<XenoLibrary> xenoStandardLibraries() {
    return {xenoMathLibrary(), xenoArraysLibrary(), xenoGPIOLibrary(), xenoTimeLibrary(), xenoEventsLibrary(),
            xenoUARTLibrary(), xenoI2CLibrary(),    xenoSPILibrary(),  xenoADCLibrary(),  xenoPWMLibrary()};
}
