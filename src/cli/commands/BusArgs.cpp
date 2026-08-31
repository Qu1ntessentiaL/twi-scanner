#include "BusArgs.hpp"
#include "cli/ParseUtil.hpp"

#include <algorithm>
#include <cctype>

namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

} // namespace

FTDevice::I2CSpeed parseI2CSpeed(const std::string &token) {
    const unsigned long kbps = parseCount(token, 1000, "I2C speed");
    switch (kbps) {
    case 100:
        return FTDevice::I2CSpeed::S100K;
    case 400:
        return FTDevice::I2CSpeed::S400K;
    case 1000:
        return FTDevice::I2CSpeed::S1M;
    default:
        throw ParseError("unsupported I2C speed '" + token + "' (expected 100, 400 or 1000 kbps)");
    }
}

FT4222_SPIMode parseSpiMode(const std::string &token) {
    const std::string t = toLower(token);
    if (t == "single" || t == "1")
        return SPI_IO_SINGLE;
    if (t == "dual" || t == "2")
        return SPI_IO_DUAL;
    if (t == "quad" || t == "4")
        return SPI_IO_QUAD;

    throw ParseError("invalid SPI mode '" + token + "' (expected single, dual or quad)");
}

FTDevice::SPIClockDivider parseSpiClockDivider(const std::string &token) {
    const unsigned long div = parseCount(token, 512, "SPI clock divider");
    switch (div) {
    case 2:
        return FTDevice::SPIClockDivider::DIV_2;
    case 4:
        return FTDevice::SPIClockDivider::DIV_4;
    case 8:
        return FTDevice::SPIClockDivider::DIV_8;
    case 16:
        return FTDevice::SPIClockDivider::DIV_16;
    case 32:
        return FTDevice::SPIClockDivider::DIV_32;
    case 64:
        return FTDevice::SPIClockDivider::DIV_64;
    case 128:
        return FTDevice::SPIClockDivider::DIV_128;
    case 256:
        return FTDevice::SPIClockDivider::DIV_256;
    case 512:
        return FTDevice::SPIClockDivider::DIV_512;
    default:
        throw ParseError("unsupported SPI clock divider '" + token +
                         "' (expected 2, 4, 8, 16, 32, 64, 128, 256 or 512)");
    }
}

FT4222_SPICPOL parseSpiPolarity(const std::string &token) {
    const std::string t = toLower(token);
    if (t == "low" || t == "idle_low")
        return CLK_IDLE_LOW;
    if (t == "high" || t == "idle_high")
        return CLK_IDLE_HIGH;

    throw ParseError("invalid SPI clock polarity '" + token + "' (expected low or high)");
}

FT4222_SPICPHA parseSpiPhase(const std::string &token) {
    const std::string t = toLower(token);
    if (t == "leading")
        return CLK_LEADING;
    if (t == "trailing")
        return CLK_TRAILING;

    throw ParseError("invalid SPI clock phase '" + token + "' (expected leading or trailing)");
}

FT4222_ClockRate parseClockRate(const std::string &token) {
    const unsigned long mhz = parseCount(token, 80, "system clock");
    switch (mhz) {
    case 24:
        return SYS_CLK_24;
    case 48:
        return SYS_CLK_48;
    case 60:
        return SYS_CLK_60;
    case 80:
        return SYS_CLK_80;
    default:
        throw ParseError("unsupported system clock '" + token + "' (expected 24, 48, 60 or 80 MHz)");
    }
}

int clockRateMHz(const FT4222_ClockRate rate) {
    switch (rate) {
    case SYS_CLK_24:
        return 24;
    case SYS_CLK_48:
        return 48;
    case SYS_CLK_60:
        return 60;
    case SYS_CLK_80:
        return 80;
    }
    return 0;
}
