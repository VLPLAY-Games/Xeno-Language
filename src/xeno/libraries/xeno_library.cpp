// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include "xeno_library.h"

#include <vector>

#include "../runtime/xeno_peripherals.h"
#include "../runtime/xeno_storage.h"

bool xenoMatchesType(XenoDataType expected, XenoDataType actual) {
    return expected == TYPE_ANY || actual == TYPE_ANY || expected == actual ||
           ((expected == TYPE_FLOAT || expected == TYPE_DOUBLE || expected == TYPE_INT64) && actual == TYPE_INT) ||
           (expected == TYPE_DOUBLE && actual == TYPE_FLOAT);
}

std::vector<XenoLibrary> xenoStandardLibraries() {
    return {xenoMathLibrary(),  xenoArraysLibrary(), xenoGPIOLibrary(),    xenoTimeLibrary(),    xenoEventsLibrary(),
            xenoUARTLibrary(),  xenoI2CLibrary(),    xenoSPILibrary(),     xenoADCLibrary(),     xenoPWMLibrary(),
            xenoTypesLibrary(), xenoBytesLibrary(),  xenoRecordsLibrary(), xenoStringsLibrary(), xenoFilesLibrary(),
            xenoNVSLibrary(),   xenoPowerLibrary()};
}
