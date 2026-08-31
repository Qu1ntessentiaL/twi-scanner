#include "BusArgs.hpp"
#include "cli/CommandUtil.hpp"
#include "cli/Commands.hpp"
#include "cli/ParseUtil.hpp"

#include <iostream>

void registerSpiCommands(CommandRouter &router) {
    router.registerCommand(
        "spi_init",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireConnection(ctx))
                return false;

            const auto tokens = readTokens(iss);
            if (tokens.size() > 4)
                return usage("spi_init [single|dual|quad] [clkDiv] [low|high] [leading|trailing]");

            // Пропущенные позиционные аргументы берут значение по умолчанию;
            // указанные обязаны быть корректными, молчаливый откат недопустим.
            const FT4222_SPIMode mode = tokens.size() > 0 ? parseSpiMode(tokens[0]) : SPI_IO_SINGLE;
            const FTDevice::SPIClockDivider clockDiv =
                tokens.size() > 1 ? parseSpiClockDivider(tokens[1])
                                  : FTDevice::SPIClockDivider::DIV_512;
            const FT4222_SPICPOL polarity =
                tokens.size() > 2 ? parseSpiPolarity(tokens[2]) : CLK_IDLE_LOW;
            const FT4222_SPICPHA phase =
                tokens.size() > 3 ? parseSpiPhase(tokens[3]) : CLK_LEADING;

            ctx.device.initSPIMaster(mode, clockDiv, polarity, phase);
            std::cout << "SPI initialized: mode=" << (tokens.empty() ? "single" : tokens[0])
                      << " clkDiv=" << (tokens.size() > 1 ? tokens[1] : "512")
                      << " pol=" << (tokens.size() > 2 ? tokens[2] : "low")
                      << " phase=" << (tokens.size() > 3 ? tokens[3] : "leading") << "\n";
            return true;
        },
        "spi_init [single|dual|quad] [clkDiv 2..512] [low|high] [leading|trailing]");

    router.registerCommand(
        "spi_send",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::SPI_Master, "spi_init"))
                return false;

            const auto data = parseByteList(iss);
            if (data.empty())
                return usage("spi_send <byte>...  (values are hex by default)");

            ctx.device.spiMasterSingleWrite(data);
            std::cout << "Wrote " << data.size() << " byte(s)\n";
            return true;
        },
        "spi_send <byte>... - write data over SPI (hex by default)");

    router.registerCommand(
        "spi_recv",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::SPI_Master, "spi_init"))
                return false;

            std::string countToken;
            if (!(iss >> countToken))
                return usage("spi_recv <count>");

            const auto count = parseCount(countToken, 0xFFFF, "byte count");
            if (count == 0)
                return fail("Nothing to read: count must be at least 1");

            const auto data = ctx.device.spiMasterSingleRead(count);
            std::cout << "Read " << data.size() << " byte(s): " << toHexDump(data) << "\n";

            if (data.size() != count)
                return fail("Short read: got " + std::to_string(data.size()) + " of " +
                            std::to_string(count) + " byte(s)");
            return true;
        },
        "spi_recv <count> - read <count> bytes over SPI");

    router.registerCommand(
        "spi_xfer",
        [](AppContext &ctx, std::istringstream &iss) {
            if (!requireMode(ctx, FTDevice::Mode::SPI_Master, "spi_init"))
                return false;

            const auto data = parseByteList(iss);
            if (data.empty())
                return usage("spi_xfer <byte>...  (values are hex by default)");

            const auto received = ctx.device.spiMasterSingleReadWrite(data);
            std::cout << "Received " << received.size() << " byte(s): " << toHexDump(received)
                      << "\n";
            return true;
        },
        "spi_xfer <byte>... - full-duplex SPI transfer (hex by default)");

    router.registerCommand(
        "spi_status",
        [](AppContext &ctx, std::istringstream &) {
            if (!requireConnection(ctx))
                return false;

            std::cout << "Device mode: " << toString(ctx.device.getDeviceMode()) << "\n"
                      << "System clock: " << clockRateMHz(ctx.device.getClockRate()) << " MHz\n"
                      << "Version: " << ctx.device.getVersionString() << "\n";
            return true;
        },
        "Show the SPI/device status");
}
