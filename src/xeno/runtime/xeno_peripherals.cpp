// Copyright 2026 VL_PLAY Games
// SPDX-License-Identifier: Apache-2.0

#include "xeno_peripherals.h"

#include <algorithm>
#include <memory>
#include <vector>
#ifdef ARDUINO_ARCH_ESP32
#include <HardwareSerial.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_arduino_version.h>
#include <soc/soc_caps.h>
#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Xeno peripheral libraries require Arduino-ESP32 3.x"
#endif
namespace {
class ESP32Peripherals : public XenoPeripherals {
    std::unique_ptr<HardwareSerial> ports[SOC_UART_NUM];
    int rx_pins[SOC_UART_NUM] = {}, tx_pins[SOC_UART_NUM] = {};
    TwoWire wire{0};
    SPIClass spi;
    bool wire_open = false, spi_open = false;
    int sda = -1, scl = -1, sck = -1, miso = -1, mosi = -1, cs = -1;
    uint32_t spi_hz = 1000000;
    uint8_t spi_mode = 0;
    struct PWM {
        int pin;
        uint8_t bits;
    };
    std::vector<PWM> pwm;
    bool pin(XenoNativeContext& context, int value, bool output, String& error) {
        if (value < 0 || value >= SOC_GPIO_PIN_COUNT || !GPIO_IS_VALID_GPIO(value) ||
            (output && !GPIO_IS_VALID_OUTPUT_GPIO(value)) ||
            std::find(context.allowed_pins.begin(), context.allowed_pins.end(), value) == context.allowed_pins.end()) {
            error = "Peripheral pin not allowed or unsupported";
            return false;
        }
        return true;
    }
    bool bytes(XenoNativeContext& context, const XenoValue& value, std::vector<uint8_t>& out, String& error) {
        if (value.array_index >= context.arrays.size()) {
            error = "Invalid byte array";
            return false;
        }
        const auto& array = context.arrays[value.array_index];
        if (array.size() > 128) {
            error = "Transfers are limited to 128 bytes";
            return false;
        }
        for (const auto& element : array) {
            if (element.type != TYPE_INT || element.int_val < 0 || element.int_val > 255) {
                error = "Transfer elements must be bytes";
                return false;
            }
            out.push_back(element.int_val);
        }
        return true;
    }

 public:
    ~ESP32Peripherals() override {
        reset();
    }
    size_t memoryUsage() const override {
        size_t used = sizeof(*this) + pwm.capacity() * sizeof(PWM) + pwm.size() * 2048;
        for (const auto& port : ports)
            if (port)
                used += 8192;  // Driver/ring-buffer reservation.
        if (wire_open)
            used += 4096;
        if (spi_open)
            used += 2048;
        return used;
    }
    void reset() override {
        for (auto& port : ports)
            if (port) {
                port->end();
                port.reset();
            }
        if (wire_open)
            wire.end();
        if (spi_open)
            spi.end();
        for (const auto& channel : pwm)
            ledcDetach(channel.pin);
        pwm.clear();
        wire_open = spi_open = false;
    }
    bool call(const String& bus, const String& op, XenoNativeContext& context, const std::vector<XenoValue>& args,
              XenoValue& result, String& error) override {
        auto n = [&](size_t i) { return args[i].int_val; };
        result = XenoValue::makeInt(0);
        auto bad = [&](const char* text) {
            error = text;
            return false;
        };
        if (bus == "uart") {
            int id = n(0);
            if (id <= 0 || id >= SOC_UART_NUM)
                return bad("UART0 is reserved; invalid UART port");
            if (op == "open") {
                if (n(1) < 300 || n(1) > 2000000 || n(2) == n(3))
                    return bad("Invalid UART configuration");
                if (!pin(context, n(2), false, error) || !pin(context, n(3), true, error))
                    return false;
                if (!context.reserve_memory(8192))
                    return bad("UART exceeds memory budget");
                if (ports[id])
                    ports[id]->end();
                ports[id].reset(new HardwareSerial(id));
                ports[id]->setRxBufferSize(256);
                ports[id]->setTxBufferSize(256);
                ports[id]->begin(n(1), SERIAL_8N1, n(2), n(3));
                rx_pins[id] = n(2);
                tx_pins[id] = n(3);
                if (!*ports[id])
                    return bad("UART initialization failed");
                return true;
            }
            if (!ports[id])
                return bad("UART is not open");
            if (op == "close") {
                ports[id]->end();
                ports[id].reset();
                return true;
            }
            if (!pin(context, rx_pins[id], false, error) || !pin(context, tx_pins[id], true, error))
                return false;
            if (op == "available")
                result = XenoValue::makeInt(ports[id]->available());
            else if (op == "read")
                result = XenoValue::makeInt(ports[id]->read());
            else if (op == "write") {
                if (n(1) < 0 || n(1) > 255)
                    return bad("UART value must be a byte");
                if (!ports[id]->availableForWrite())
                    return bad("UART transmit buffer full");
                result = XenoValue::makeInt(ports[id]->write(static_cast<uint8_t>(n(1))));
            } else
                return bad("Unknown UART operation");
            return true;
        }
        if (bus == "i2c") {
            if (op == "open") {
                if (!pin(context, n(0), true, error) || !pin(context, n(1), true, error))
                    return false;
                if (n(0) == n(1) || n(2) < 10000 || n(2) > 1000000 || n(3) < 1 || n(3) > 50)
                    return bad("Invalid I2C frequency, timeout or pins");
                if (!context.reserve_memory(4096))
                    return bad("I2C exceeds memory budget");
                if (wire_open)
                    wire.end();
                wire_open = wire.begin(n(0), n(1), n(2));
                if (!wire_open)
                    return bad("I2C initialization failed");
                wire.setTimeOut(n(3));
                sda = n(0);
                scl = n(1);
                return true;
            }
            if (op == "close") {
                if (wire_open)
                    wire.end();
                wire_open = false;
                return true;
            }
            if (!wire_open || !pin(context, sda, true, error) || !pin(context, scl, true, error))
                return bad("I2C not open or pins denied");
            if (n(0) < 8 || n(0) > 119)
                return bad("I2C address must be 8..119");
            if (op == "write") {
                std::vector<uint8_t> data;
                if (!bytes(context, args[1], data, error))
                    return false;
                wire.beginTransmission(n(0));
                if (wire.write(data.data(), data.size()) != data.size())
                    return bad("I2C write buffer full");
                uint8_t status = wire.endTransmission(args[2].bool_val);
                if (status)
                    return bad("I2C transaction failed (NACK/timeout)");
                result = XenoValue::makeInt(data.size());
                return true;
            }
            if (op == "read") {
                if (n(1) < 0 || n(1) > 128)
                    return bad("I2C read length must be 0..128");
                result = context.make_array(n(1));
                if (result.type != TYPE_ARRAY)
                    return bad("I2C result exceeds memory budget");
                size_t received = wire.requestFrom(static_cast<uint8_t>(n(0)), static_cast<size_t>(n(1)), args[2].bool_val);
                if (received != static_cast<size_t>(n(1)))
                    return bad("Short I2C read");
                for (int i = 0; i < n(1); ++i)
                    context.arrays[result.array_index][i] = XenoValue::makeInt(wire.read());
                return true;
            }
        }
        if (bus == "spi") {
            if (op == "open") {
                if (!pin(context, n(0), true, error) || !pin(context, n(1), false, error) || !pin(context, n(2), true, error) ||
                    !pin(context, n(3), true, error))
                    return false;
                for (unsigned i = 0; i < 4; ++i)
                    for (unsigned j = i + 1; j < 4; ++j)
                        if (n(i) == n(j))
                            return bad("SPI pins must be distinct");
                if (n(4) < 10000 || n(4) > 40000000 || n(5) < 0 || n(5) > 3)
                    return bad("Invalid SPI clock or mode");
                if (!context.reserve_memory(2048))
                    return bad("SPI exceeds memory budget");
                if (spi_open)
                    spi.end();
                sck = n(0);
                miso = n(1);
                mosi = n(2);
                cs = n(3);
                spi_hz = n(4);
                spi_mode = n(5);
                spi.begin(sck, miso, mosi, cs);
                pinMode(cs, OUTPUT);
                digitalWrite(cs, HIGH);
                spi_open = true;
                return true;
            }
            if (op == "close") {
                if (spi_open)
                    spi.end();
                spi_open = false;
                return true;
            }
            if (!spi_open || !pin(context, sck, true, error) || !pin(context, miso, false, error) ||
                !pin(context, mosi, true, error) || !pin(context, cs, true, error))
                return bad("SPI not open or pins denied");
            std::vector<uint8_t> data;
            if (!bytes(context, args[0], data, error))
                return false;
            result = context.make_array(data.size());
            if (result.type != TYPE_ARRAY)
                return bad("SPI result exceeds memory budget");
            spi.beginTransaction(SPISettings(spi_hz, MSBFIRST, spi_mode));
            digitalWrite(cs, LOW);
            for (size_t i = 0; i < data.size(); ++i)
                context.arrays[result.array_index][i] = XenoValue::makeInt(spi.transfer(data[i]));
            digitalWrite(cs, HIGH);
            spi.endTransaction();
            return true;
        }
        if (bus == "adc") {
            if (op == "resolution") {
                if (n(0) < 9 || n(0) > 12)
                    return bad("Portable ADC resolution is 9..12 bits");
                analogReadResolution(n(0));
                return true;
            }
            if (!pin(context, n(0), false, error))
                return false;
            if (digitalPinToAnalogChannel(n(0)) < 0)
                return bad("Pin has no ADC channel");
            if (op == "attenuation") {
                if (n(1) < 0 || n(1) > 3)
                    return bad("ADC attenuation must be 0..3");
                analogSetPinAttenuation(n(0), static_cast<adc_attenuation_t>(n(1)));
                return true;
            }
            result = XenoValue::makeInt(op == "millivolts" ? analogReadMilliVolts(n(0)) : analogRead(n(0)));
            return true;
        }
        if (bus == "pwm") {
            if (!pin(context, n(0), true, error))
                return false;
            auto found = std::find_if(pwm.begin(), pwm.end(), [&](const PWM& value) { return value.pin == n(0); });
            if (op == "attach") {
                if (found != pwm.end())
                    return bad("PWM pin already attached");
                if (n(1) < 1 || n(1) > 40000000 || n(2) < 1 || n(2) > 14)
                    return bad("Invalid PWM configuration");
                if (!context.reserve_memory(2048 + sizeof(PWM) * (pwm.capacity() + 2)))
                    return bad("PWM exceeds memory budget");
                if (!ledcAttach(n(0), n(1), n(2)))
                    return bad("No PWM channel or unsupported frequency/resolution");
                pwm.push_back({n(0), static_cast<uint8_t>(n(2))});
                return true;
            }
            if (found == pwm.end())
                return bad("PWM pin is not attached");
            if (op == "detach") {
                ledcDetach(n(0));
                pwm.erase(found);
                return true;
            }
            if (n(1) < 0 || static_cast<uint32_t>(n(1)) >= (1U << found->bits))
                return bad("PWM duty out of range");
            if (!ledcWrite(n(0), n(1)))
                return bad("PWM write failed");
            return true;
        }
        return bad("Unknown peripheral operation");
    }
};
}  // namespace
#endif
std::unique_ptr<XenoPeripherals> xenoESP32Peripherals() {
#ifdef ARDUINO_ARCH_ESP32
    return std::unique_ptr<XenoPeripherals>(new ESP32Peripherals());
#else
    return std::unique_ptr<XenoPeripherals>();
#endif
}
