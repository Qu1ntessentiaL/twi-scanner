#include "cli/CommandUtil.hpp"
#include "cli/Commands.hpp"

#include <iostream>

void registerCoreCommands(CommandRouter &router) {
    const auto doExit = [](AppContext &ctx, std::istringstream &) {
        ctx.shouldExit = true;
        return true;
    };
    router.registerCommand("exit", doExit, "Exit the CLI");
    router.registerCommand("quit", doExit, "Alias for exit");

    router.registerCommand(
        "clear",
        [](AppContext &, std::istringstream &) {
            std::cout << "\033[2J\033[H" << std::flush;
            return true;
        },
        "Clear the screen");

    router.registerCommand(
        "help",
        [&router](AppContext &, std::istringstream &iss) {
            std::string topic;
            iss >> topic;

            if (!topic.empty()) {
                const std::string *desc = router.findDescription(topic);
                if (!desc)
                    return fail("Unknown command: " + topic);

                std::cout << topic;
                if (!desc->empty())
                    std::cout << " - " << *desc;
                std::cout << "\n";
                return true;
            }

            std::cout << "Available commands:\n";
            for (const auto &c : router.listCommands()) {
                std::cout << "  " << c.first;
                if (!c.second.empty())
                    std::cout << " - " << c.second;
                std::cout << "\n";
            }
            return true;
        },
        "Show help (usage: help [command])");
}

void registerAllCommands(CommandRouter &router) {
    registerCoreCommands(router);
    registerDeviceCommands(router);
    registerI2cCommands(router);
    registerSpiCommands(router);
    registerGpioCommands(router);
}
