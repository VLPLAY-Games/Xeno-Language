#include "xeno_library.h"

bool xenoMatchesType(XenoDataType expected, XenoDataType actual) {
    return expected == TYPE_ANY || actual == TYPE_ANY || expected == actual ||
           (expected == TYPE_FLOAT && actual == TYPE_INT);
}

std::vector<XenoLibrary> xenoStandardLibraries() {
    return {xenoMathLibrary(), xenoArraysLibrary(), xenoGPIOLibrary(), xenoTimeLibrary()};
}
