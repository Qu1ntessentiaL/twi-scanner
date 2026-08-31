#include "GpioArgs.hpp"
#include "cli/CommandUtil.hpp"
#include "cli/Commands.hpp"
#include "cli/ParseUtil.hpp"

#include <iostream>

namespace {

/**
 * @brief Предупредить о выводах, которые нельзя использовать как выход
 *
 * FT4222 сообщает об этом только при попытке записи, поэтому проверка
 * аппаратной конфигурации выполняется сразу после инициализации.
 */
void warnUnsupportedOutputs(const AppContext &ctx, const std::array<GPIO_Dir, 4> &dirs) {
    for (int p = 0; p < 4; ++p) {
        if (dirs[static_cast<size_t>(p)] != GPIO_OUTPUT)
            continue;
        if (ctx.device.gpioPortSupportsOutput(static_cast<GPIO_Port>(p)))
            continue;

        std::cerr << "Warning: P" << p
                  << " is not a general-purpose output in this chip mode. "
                     "Use GPIO0 or GPIO1, or change the FT4222 hardware mode.\n";
    }
}

} // namespace

void registerGpioCommands(CommandRouter &router) {
    router.registerCommand(
        "gpio_init",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireConnection(ctx))
                return false;

            const auto request =
                parseGpioInitArgs(readTokens(iss), ctx.device.gpioDirections());

            ctx.device.initGPIO(request.directions);
            std::cout << "GPIO initialized: " << formatGpioDirs(request.directions) << "\n";
            std::cout << ctx.device.getChipModeDescription() << "\n";
            warnUnsupportedOutputs(ctx, request.directions);
            return true;
        },
        "gpio_init [<pin> <in|out>]... | gpio_init <in|out> x4 - pin form keeps the other pins");

    router.registerCommand(
        "gpio_read",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::GPIO, "gpio_init"))
                return false;

            std::string token;
            if (!(iss >> token))
                return usage("gpio_read <pin 0-3>");

            const int pin = parseGpioPin(token);
            const bool value = ctx.device.readGPIO(static_cast<GPIO_Port>(pin));
            std::cout << "P" << pin << " = " << (value ? 1 : 0) << "\n";
            return true;
        },
        "gpio_read <pin 0-3> - read one GPIO pin");

    router.registerCommand(
        "gpio_write",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::GPIO, "gpio_init"))
                return false;

            std::string pinToken;
            std::string valueToken;
            if (!(iss >> pinToken >> valueToken))
                return usage("gpio_write <pin 0-3> <0|1>");

            const int pin = parseGpioPin(pinToken);
            const auto value = parseCount(valueToken, 1, "GPIO level");

            const auto dirs = ctx.device.gpioDirections();
            if (dirs[static_cast<size_t>(pin)] != GPIO_OUTPUT) {
                return fail("P" + std::to_string(pin) + " is configured as input. Run: gpio_init " +
                            std::to_string(pin) + " out");
            }
            if (!ctx.device.gpioPortSupportsOutput(static_cast<GPIO_Port>(pin))) {
                return fail("P" + std::to_string(pin) + " cannot be driven as output. " +
                            ctx.device.getChipModeDescription());
            }

            ctx.device.writeGPIO(static_cast<GPIO_Port>(pin), value != 0);
            std::cout << "P" << pin << " set to " << value << "\n";
            return true;
        },
        "gpio_write <pin 0-3> <0|1> - drive one GPIO output");

    router.registerCommand(
        "gpio_status",
        [](AppContext &ctx, std::istringstream &) {
            if (!requireMode(ctx, FTDevice::Mode::GPIO, "gpio_init"))
                return false;

            std::cout << "Directions: " << formatGpioDirs(ctx.device.gpioDirections()) << "\n";

            // Отдельный вывод может быть недоступен в текущей конфигурации чипа;
            // это не повод скрывать состояние остальных.
            std::cout << "Levels    :";
            for (int p = 0; p < 4; ++p) {
                std::cout << " P" << p << "=";
                try {
                    std::cout << (ctx.device.readGPIO(static_cast<GPIO_Port>(p)) ? 1 : 0);
                } catch (const std::exception &) {
                    std::cout << "n/a";
                }
            }
            std::cout << "\n";
            return true;
        },
        "gpio_status - show GPIO directions and levels");
}
