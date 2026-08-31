#include "BusArgs.hpp"
#include "GpioArgs.hpp"
#include "cli/CommandUtil.hpp"
#include "cli/Commands.hpp"
#include "cli/ParseUtil.hpp"

#include <iostream>

namespace {

/**
 * @brief Напечатать строку состояния, не прерывая вывод при ошибке запроса
 *
 * Команда status полезна именно тогда, когда часть запросов к устройству
 * не работает, поэтому неудача одного поля не должна скрывать остальные.
 */
template <typename Fn>
void printField(const char *label, Fn &&query) {
    std::cout << label << ": ";
    try {
        std::cout << query() << "\n";
    } catch (const std::exception &ex) {
        std::cout << "(error) " << ex.what() << "\n";
    }
}

} // namespace

void registerDeviceCommands(CommandRouter &router) {
    router.registerCommand(
        "devices",
        [](AppContext &, std::istringstream &) {
            DeviceEnumerator::printDevices();
            return true;
        },
        "List FT4222 devices");

    router.registerCommand(
        "connect",
        [](AppContext &ctx, std::istringstream &iss) {
            const auto tokens = readTokens(iss);
            const bool serialFlag = !tokens.empty() && (tokens[0] == "--serial" ||
                                                        tokens[0] == "serial");
            const size_t expected = serialFlag ? 2 : 1;
            if (tokens.size() != expected)
                return usage("connect <index> | connect --serial <sn> | connect s:<sn>");

            std::string serial;
            if (serialFlag) {
                serial = tokens[1];
            } else if (tokens[0].compare(0, 2, "s:") == 0) {
                serial = tokens[0].substr(2);
                if (serial.empty())
                    return usage("connect s:<serial>");
            }

            if (!serial.empty()) {
                ctx.device.openBySerial(serial);
                std::cout << "Connected to device serial " << serial << "\n";
                return true;
            }

            const auto index = parseCount(tokens[0], 127, "device index");
            ctx.device.open(static_cast<uint32_t>(index));
            std::cout << "Connected to device index " << index << "\n";
            return true;
        },
        "Connect: connect <index> | connect --serial <sn> | connect s:<sn>");

    router.registerCommand(
        "disconnect",
        [](AppContext &ctx, std::istringstream &) {
            if (!ctx.isConnected())
                return fail("Not connected.");

            ctx.device.close();
            std::cout << "Disconnected\n";
            return true;
        },
        "Disconnect from device");

    router.registerCommand(
        "status",
        [](AppContext &ctx, std::istringstream &) {
            std::cout << "Connected: " << (ctx.isConnected() ? "yes" : "no") << "\n";
            if (!ctx.isConnected())
                return true;

            printField("Version", [&] { return ctx.device.getVersionString(); });
            printField("Device mode", [&] { return toString(ctx.device.getDeviceMode()); });
            printField("System clock", [&] {
                return std::to_string(clockRateMHz(ctx.device.getClockRate())) + " MHz";
            });
            printField("Chip mode", [&] { return ctx.device.getChipModeDescription(); });

            if (ctx.device.gpioInitialized())
                std::cout << "GPIO config: " << formatGpioDirs(ctx.device.gpioDirections()) << "\n";

            return true;
        },
        "Show device connection status");

    router.registerCommand(
        "clock",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireConnection(ctx))
                return false;

            std::string token;
            if (!(iss >> token)) {
                std::cout << "System clock: " << clockRateMHz(ctx.device.getClockRate())
                          << " MHz\n";
                return true;
            }

            const FT4222_ClockRate rate = parseClockRate(token);
            ctx.device.setClockRate(rate);
            std::cout << "System clock set to " << clockRateMHz(rate) << " MHz\n";
            return true;
        },
        "clock [24|48|60|80] - show or set the FT4222 system clock in MHz");

    router.registerCommand(
        "reset_chip",
        [](AppContext &ctx, std::istringstream &) {
            if (!requireConnection(ctx))
                return false;

            ctx.device.resetChip();
            std::cout << "Chip reset; re-run i2c_init, spi_init or gpio_init\n";
            return true;
        },
        "Reset the FT4222 chip (clears the active mode)");
}
