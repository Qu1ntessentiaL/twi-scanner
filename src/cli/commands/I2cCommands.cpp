#include "BusArgs.hpp"
#include "cli/CommandUtil.hpp"
#include "cli/Commands.hpp"
#include "cli/ParseUtil.hpp"
#include "platform/Interrupt.hpp"

#include <iostream>

void registerI2cCommands(CommandRouter &router) {
    router.registerCommand(
        "i2c_init",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireConnection(ctx))
                return false;

            std::string token;
            const FTDevice::I2CSpeed speed =
                (iss >> token) ? parseI2CSpeed(token) : FTDevice::I2CSpeed::S400K;

            ctx.device.initI2CMaster(speed);
            std::cout << "I2C initialized at " << static_cast<int>(speed) << " kbps\n";
            return true;
        },
        "i2c_init [100|400|1000] - initialize I2C master (default 400 kbps)");

    router.registerCommand(
        "i2c_send",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::I2C_Master, "i2c_init"))
                return false;

            std::string addrToken;
            if (!(iss >> addrToken))
                return usage("i2c_send <addr> <byte>...  (values are hex by default)");

            const uint8_t addr = parseI2CAddress(addrToken);
            const auto data = parseByteList(iss);
            if (data.empty())
                return fail("No data to send. Usage: i2c_send <addr> <byte>...");

            ctx.device.i2cMasterWrite(addr, data);
            std::cout << "Wrote " << data.size() << " byte(s) to " << toHexByte(addr) << "\n";
            return true;
        },
        "i2c_send <addr> <byte>... - write data to an I2C device (hex by default)");

    router.registerCommand(
        "i2c_recv",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::I2C_Master, "i2c_init"))
                return false;

            std::string addrToken;
            std::string countToken;
            if (!(iss >> addrToken >> countToken))
                return usage("i2c_recv <addr> <count>");

            const uint8_t addr = parseI2CAddress(addrToken);
            const auto count = parseCount(countToken, 0xFFFF, "byte count");
            if (count == 0)
                return fail("Nothing to read: count must be at least 1");

            const auto data = ctx.device.i2cMasterRead(addr, count);
            std::cout << "Read " << data.size() << " byte(s) from " << toHexByte(addr) << ": "
                      << toHexDump(data) << "\n";

            if (data.size() != count)
                return fail("Short read: got " + std::to_string(data.size()) + " of " +
                            std::to_string(count) + " byte(s)");
            return true;
        },
        "i2c_recv <addr> <count> - read <count> bytes from an I2C device");

    router.registerCommand(
        "i2c_scan",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::I2C_Master, "i2c_init"))
                return false;

            const auto tokens = readTokens(iss);
            if (tokens.size() > 2)
                return usage("i2c_scan [start] [end]");

            const uint8_t start = tokens.empty() ? 0x03 : parseI2CAddress(tokens[0]);
            const uint8_t end = tokens.size() < 2 ? 0x77 : parseI2CAddress(tokens[1]);

            interrupt::reset();
            const auto found = ctx.device.scanI2CBus(start, end, &interrupt::requested);
            const bool aborted = interrupt::requested();
            interrupt::reset();

            if (found.empty())
                std::cout << "No devices found\n";
            else
                std::cout << "Found " << found.size() << " device(s): " << toHexDump(found) << "\n";

            if (aborted)
                return fail("Scan interrupted");
            return true;
        },
        "i2c_scan [start] [end] - scan the I2C bus (default 0x03..0x77, Ctrl-C aborts)");

    router.registerCommand(
        "i2c_status",
        [](AppContext &ctx, std::istringstream &) {
            if (!requireMode(ctx, FTDevice::Mode::I2C_Master, "i2c_init"))
                return false;

            std::cout << "I2C controller status: " << toHexByte(ctx.device.i2cMasterGetStatus())
                      << "\n";
            return true;
        },
        "Show the I2C controller status byte");

    router.registerCommand(
        "i2c_reset",
        [](AppContext &ctx, std::istringstream &) {
            if (!requireMode(ctx, FTDevice::Mode::I2C_Master, "i2c_init"))
                return false;

            ctx.device.i2cMasterResetBus();
            std::cout << "I2C bus reset\n";
            return true;
        },
        "Reset the I2C bus");
}
