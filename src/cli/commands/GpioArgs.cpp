#include "GpioArgs.hpp"
#include "cli/ParseUtil.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

const char *kGpioInitUsage = "gpio_init [<pin> <in|out>]... | gpio_init <in|out> x4";

} // namespace

int parseGpioPin(const std::string &token) {
    const std::string t = toLower(token);

    std::string digits;
    if (t.rfind("gpio", 0) == 0)
        digits = t.substr(4);
    else if (t.size() > 1 && (t[0] == 'd' || t[0] == 'p'))
        digits = t.substr(1);
    else
        digits = t;

    if (digits.empty())
        throw ParseError("invalid GPIO pin '" + token + "' (expected 0-3, d0-d3 or gpio0-gpio3)");

    try {
        return static_cast<int>(parseNumber(digits, NumberBase::Decimal, 0, 3, "GPIO pin"));
    } catch (const ParseError &) {
        throw ParseError("invalid GPIO pin '" + token + "' (expected 0-3, d0-d3 or gpio0-gpio3)");
    }
}

GPIO_Dir parseGpioDir(const std::string &token) {
    const std::string t = toLower(token);
    if (t == "in" || t == "input")
        return GPIO_INPUT;
    if (t == "out" || t == "output")
        return GPIO_OUTPUT;

    throw ParseError("invalid GPIO direction '" + token + "' (expected in, input, out or output)");
}

bool looksLikeGpioDir(const std::string &token) {
    const std::string t = toLower(token);
    return t == "in" || t == "input" || t == "out" || t == "output";
}

GpioInitRequest parseGpioInitArgs(const std::vector<std::string> &tokens,
                                  const std::array<GPIO_Dir, 4> &current) {
    if (tokens.empty())
        return {current, false};

    const bool allDirections =
        std::all_of(tokens.begin(), tokens.end(), [](const std::string &t) {
            return looksLikeGpioDir(t);
        });

    if (allDirections) {
        if (tokens.size() != 4) {
            throw ParseError("expected exactly 4 directions for P0..P3, got " +
                             std::to_string(tokens.size()) + " — usage: " + kGpioInitUsage);
        }

        std::array<GPIO_Dir, 4> dirs{};
        for (size_t i = 0; i < dirs.size(); ++i)
            dirs[i] = parseGpioDir(tokens[i]);
        return {dirs, true};
    }

    if (tokens.size() % 2 != 0) {
        throw ParseError("each pin needs a direction — usage: " + std::string(kGpioInitUsage));
    }

    std::array<GPIO_Dir, 4> dirs = current;
    for (size_t i = 0; i < tokens.size(); i += 2) {
        const int pin = parseGpioPin(tokens[i]);
        dirs[static_cast<size_t>(pin)] = parseGpioDir(tokens[i + 1]);
    }
    return {dirs, false};
}

std::string formatGpioDirs(const std::array<GPIO_Dir, 4> &dirs) {
    std::ostringstream oss;
    for (size_t i = 0; i < dirs.size(); ++i) {
        if (i)
            oss << ' ';
        oss << 'P' << i << '=' << (dirs[i] == GPIO_OUTPUT ? "out" : "in");
    }
    return oss.str();
}
