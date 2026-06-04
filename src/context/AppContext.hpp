#pragma once

#include "ft4222/ft4222.hpp"

#include <array>

enum class DeviceMode {
    None,
    I2C,
    SPI,
    GPIO
};

struct AppContext {
    FTDevice device;
    DeviceMode mode = DeviceMode::None;
    std::array<GPIO_Dir, 4> gpioDirs = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
    bool gpioDirsSet = false;

    bool isConnected() const { return device.isOpen(); }

    void reset() {
        mode = DeviceMode::None;
        gpioDirsSet = false;
        gpioDirs = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
    }
};
