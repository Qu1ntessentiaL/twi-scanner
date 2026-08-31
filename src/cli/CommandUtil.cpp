#include "CommandUtil.hpp"
#include "ParseUtil.hpp"

#include <iomanip>
#include <iostream>
#include <limits>

bool fail(const std::string &message) {
    std::cerr << message << "\n";
    return false;
}

bool usage(const std::string &text) {
    std::cerr << "Usage: " << text << "\n";
    return false;
}

std::string toHexDump(const std::vector<uint8_t> &data) {
    std::ostringstream oss;
    oss << std::hex << std::uppercase << std::setfill('0');
    for (size_t i = 0; i < data.size(); ++i) {
        if (i)
            oss << ' ';
        oss << std::setw(2) << static_cast<unsigned>(data[i]);
    }
    return oss.str();
}

std::string toHexByte(const uint8_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << std::setfill('0') << std::setw(2)
        << static_cast<unsigned>(value);
    return oss.str();
}

std::vector<std::string> readTokens(std::istringstream &iss) {
    std::vector<std::string> tokens;
    std::string token;
    while (iss >> token)
        tokens.push_back(token);
    return tokens;
}

std::vector<uint8_t> parseByteList(std::istringstream &iss) {
    std::vector<uint8_t> data;
    for (const auto &token : readTokens(iss)) {
        if (data.size() == std::numeric_limits<uint16_t>::max())
            throw ParseError("too many data bytes (the transfer limit is 65535)");
        data.push_back(parseByte(token));
    }
    return data;
}

bool requireConnection(const AppContext &ctx) {
    if (ctx.isConnected())
        return true;

    return fail("Not connected. Use 'connect <index>' or 'connect --serial <sn>' first.");
}

bool requireMode(const AppContext &ctx, const FTDevice::Mode mode, const char *initCommand) {
    if (!requireConnection(ctx))
        return false;

    const FTDevice::Mode current = ctx.device.getDeviceMode();
    if (current == mode)
        return true;

    return fail(std::string("Device mode is ") + toString(current) + ", but " + toString(mode) +
                " is required. Run '" + initCommand + "' first.");
}
