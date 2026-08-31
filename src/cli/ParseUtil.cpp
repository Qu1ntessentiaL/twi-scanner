#include "ParseUtil.hpp"

#include <iomanip>
#include <limits>
#include <sstream>

namespace {

int digitValue(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

struct Prefix {
    unsigned base;
    size_t length;
};

Prefix detectPrefix(const std::string &text, NumberBase defaultBase) {
    const unsigned fallback = defaultBase == NumberBase::Hex ? 16u : 10u;
    if (text.size() < 3 || text[0] != '0')
        return {fallback, 0};

    switch (text[1]) {
    case 'x':
    case 'X':
        return {16, 2};
    case 'b':
    case 'B':
        // При шестнадцатеричном основании "0b1" — это допустимое число 0x0B1,
        // поэтому двоичный префикс распознаётся только в десятичном контексте.
        return defaultBase == NumberBase::Hex ? Prefix{fallback, 0} : Prefix{2, 2};
    case 'o':
    case 'O':
        return {8, 2};
    default:
        return {fallback, 0};
    }
}

std::string describeBase(unsigned base) {
    switch (base) {
    case 2:
        return "binary";
    case 8:
        return "octal";
    case 16:
        return "hexadecimal";
    default:
        return "decimal";
    }
}

std::string formatRange(unsigned long min, unsigned long max, unsigned base) {
    std::ostringstream oss;
    if (base != 16) {
        oss << min << ".." << max;
        return oss.str();
    }

    // Одинаковая ширина разрядов делает границы диапазона читаемыми: 0x00..0x7F
    const int width = max <= 0xFF ? 2 : (max <= 0xFFFF ? 4 : 8);
    oss << std::hex << std::uppercase << std::setfill('0');
    oss << "0x" << std::setw(width) << min << "..0x" << std::setw(width) << max;
    return oss.str();
}

} // namespace

unsigned long parseNumber(const std::string &text, NumberBase defaultBase, unsigned long min,
                          unsigned long max, const char *what) {
    if (text.empty())
        throw ParseError(std::string("missing ") + what);

    const Prefix prefix = detectPrefix(text, defaultBase);
    const std::string digits = text.substr(prefix.length);

    if (digits.empty())
        throw ParseError(std::string("invalid ") + what + " '" + text + "': no digits after prefix");

    unsigned long value = 0;
    for (const char c : digits) {
        const int digit = digitValue(c);
        if (digit < 0 || static_cast<unsigned>(digit) >= prefix.base) {
            throw ParseError(std::string("invalid ") + what + " '" + text + "': '" + c +
                             "' is not a " + describeBase(prefix.base) + " digit");
        }
        if (value > (std::numeric_limits<unsigned long>::max() - static_cast<unsigned long>(digit)) /
                        prefix.base) {
            throw ParseError(std::string("invalid ") + what + " '" + text + "': value too large");
        }
        value = value * prefix.base + static_cast<unsigned long>(digit);
    }

    if (value < min || value > max) {
        throw ParseError(std::string(what) + " '" + text + "' is out of range (expected " +
                         formatRange(min, max, prefix.base) + ")");
    }

    return value;
}

uint8_t parseByte(const std::string &text) {
    return static_cast<uint8_t>(parseNumber(text, NumberBase::Hex, 0, 0xFF, "data byte"));
}

uint8_t parseI2CAddress(const std::string &text) {
    return static_cast<uint8_t>(parseNumber(text, NumberBase::Hex, 0, 0x7F, "I2C address"));
}

unsigned long parseCount(const std::string &text, unsigned long max, const char *what) {
    return parseNumber(text, NumberBase::Decimal, 0, max, what);
}
