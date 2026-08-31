// Интеграционные проверки команд поверх mock-бэкенда: они и фиксируют
// контракт «код возврата отражает результат, диагностика идёт в stderr».

#include "TestSupport.hpp"

#ifndef TWI_MOCK_FT4222

// Страховка на случай сборки этого файла с настоящим бэкендом: тест выполняет
// connect и запись на шину, поэтому запускать его на живом железе нельзя.
int main() {
    std::cout << "test_commands: skipped (requires the mock backend)\n";
    return 0;
}

#else

#include "cli/CommandRouter.hpp"
#include "cli/Commands.hpp"
#include "cli/commands/GpioArgs.hpp"

#include <string>
#include <vector>

namespace {

/// Реестр со всеми командами и контекст одного сеанса
struct Session {
    CommandRouter router;
    AppContext ctx;

    Session() { registerAllCommands(router); }

    ExecStatus run(const std::string &line) {
        ExecStatus status = ExecStatus::Empty;
        last = testing::capture([&] { status = router.execute(ctx, line); });
        return status;
    }

    /// Выполнить подготовительные команды, ожидая успех каждой
    void arrange(const std::vector<std::string> &lines) {
        for (const auto &line : lines) {
            if (!isSuccess(run(line)))
                testing::reportFailure(__FILE__, __LINE__, "setup command failed: " + line);
        }
    }

    testing::Captured last;
};

void testConnectLifecycle() {
    Session s;

    TWI_CHECK(s.run("connect 0") == ExecStatus::Ok);
    TWI_CHECK(s.ctx.isConnected());

    // Повторное подключение обязано быть ошибкой, а не молчаливой заменой хэндла
    TWI_CHECK(s.run("connect 0") == ExecStatus::Failed);
    TWI_CHECK(s.ctx.isConnected());

    TWI_CHECK(s.run("disconnect") == ExecStatus::Ok);
    TWI_CHECK(!s.ctx.isConnected());
    TWI_CHECK(s.run("disconnect") == ExecStatus::Failed);

    TWI_CHECK(s.run("connect --serial MOCK0001") == ExecStatus::Ok);
    TWI_CHECK(s.run("disconnect") == ExecStatus::Ok);
    TWI_CHECK(s.run("connect s:MOCK0001") == ExecStatus::Ok);
    TWI_CHECK(s.run("disconnect") == ExecStatus::Ok);

    TWI_CHECK(s.run("connect") == ExecStatus::Failed);
    TWI_CHECK(s.run("connect --serial") == ExecStatus::Failed);
    TWI_CHECK(s.run("connect nonsense") == ExecStatus::Failed);
}

void testCommandsRequireConnection() {
    Session s;
    for (const char *line : {"i2c_init", "i2c_send 50 ff", "i2c_scan", "spi_init", "gpio_init",
                             "gpio_read 0", "clock", "reset_chip"}) {
        TWI_CHECK(s.run(line) == ExecStatus::Failed);
    }
}

// Регрессия: "i2c_scan zz" завершал процесс через std::terminate,
// потому что разбор аргументов выполнялся вне блока перехвата исключений.
void testBadArgumentsFailWithoutCrashing() {
    Session s;
    s.arrange({"connect 0", "i2c_init"});

    for (const char *line : {"i2c_scan zz", "i2c_scan 0x03 zz", "i2c_scan 1 2 3",
                             "i2c_send zz ff", "i2c_send 50 zz", "i2c_recv 50 zz",
                             "i2c_recv 50", "i2c_init 200"}) {
        TWI_CHECK(s.run(line) == ExecStatus::Failed);
    }
}

// Регрессия: адрес 999 молча усекался до 0xE7 и запись уходила чужому устройству.
void testOutOfRangeValuesRejected() {
    Session s;
    s.arrange({"connect 0", "i2c_init"});

    TWI_CHECK(s.run("i2c_send 999 ff") == ExecStatus::Failed);
    TWI_CHECK(s.run("i2c_send 80 ff") == ExecStatus::Failed);
    TWI_CHECK(s.run("i2c_send 50 100") == ExecStatus::Failed);
    TWI_CHECK(s.run("i2c_send 0x50 12nonsense") == ExecStatus::Failed);

    TWI_CHECK(s.run("i2c_send 7f ff") == ExecStatus::Ok);
}

void testDiagnosticsGoToStderr() {
    Session s;

    TWI_CHECK(s.run("i2c_send 50 ff") == ExecStatus::Failed);
    TWI_CHECK(s.last.out.empty());
    TWI_CHECK(s.last.err.find("Not connected") != std::string::npos);

    TWI_CHECK(s.run("definitely_not_a_command") == ExecStatus::UnknownCommand);
    TWI_CHECK(s.last.out.empty());
    TWI_CHECK(s.last.err.find("Unknown command") != std::string::npos);

    // Подсказка по использованию — тоже диагностика
    TWI_CHECK(s.run("connect") == ExecStatus::Failed);
    TWI_CHECK(s.last.out.empty());
    TWI_CHECK(s.last.err.find("Usage:") != std::string::npos);
}

void testModeEnforcement() {
    Session s;
    s.arrange({"connect 0", "i2c_init"});

    TWI_CHECK(s.ctx.device.getDeviceMode() == FTDevice::Mode::I2C_Master);
    TWI_CHECK(s.run("i2c_send 50 ff") == ExecStatus::Ok);

    // В режиме I2C команды SPI и GPIO должны отказывать с внятной подсказкой
    TWI_CHECK(s.run("spi_send ff") == ExecStatus::Failed);
    TWI_CHECK(s.last.err.find("spi_init") != std::string::npos);
    TWI_CHECK(s.run("gpio_read 0") == ExecStatus::Failed);
    TWI_CHECK(s.last.err.find("gpio_init") != std::string::npos);

    s.arrange({"spi_init"});
    TWI_CHECK(s.ctx.device.getDeviceMode() == FTDevice::Mode::SPI_Master);
    TWI_CHECK(s.run("i2c_send 50 ff") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_send ff") == ExecStatus::Ok);

    // reset_chip снимает режим, дальше нужна повторная инициализация
    s.arrange({"reset_chip"});
    TWI_CHECK(s.ctx.device.getDeviceMode() == FTDevice::Mode::Unknown);
    TWI_CHECK(s.run("spi_send ff") == ExecStatus::Failed);
}

void testI2cDataPath() {
    Session s;
    s.arrange({"connect 0", "i2c_init 100"});

    TWI_CHECK(s.run("i2c_send 50 de ad be ef") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("4 byte(s)") != std::string::npos);
    TWI_CHECK(s.last.out.find("0x50") != std::string::npos);

    TWI_CHECK(s.run("i2c_recv 50 3") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("00 00 00") != std::string::npos);

    TWI_CHECK(s.run("i2c_recv 50 0") == ExecStatus::Failed);
    TWI_CHECK(s.run("i2c_send 50") == ExecStatus::Failed);

    TWI_CHECK(s.run("i2c_scan") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("No devices found") != std::string::npos);
    TWI_CHECK(s.run("i2c_status") == ExecStatus::Ok);
    TWI_CHECK(s.run("i2c_reset") == ExecStatus::Ok);
}

// Регрессия: пропущенные позиционные аргументы не должны ломать разбор,
// а указанные неверно — не должны молча заменяться значением по умолчанию.
void testSpiInitArgumentHandling() {
    Session s;
    s.arrange({"connect 0"});

    TWI_CHECK(s.run("spi_init") == ExecStatus::Ok);
    TWI_CHECK(s.run("spi_init dual") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("clkDiv=512") != std::string::npos);
    TWI_CHECK(s.run("spi_init quad 8") == ExecStatus::Ok);
    TWI_CHECK(s.run("spi_init single 8 high trailing") == ExecStatus::Ok);

    TWI_CHECK(s.run("spi_init silly") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_init dual 3") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_init dual 8 sideways") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_init dual 8 low later") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_init dual 8 low leading extra") == ExecStatus::Failed);
}

void testSpiDataPath() {
    Session s;
    s.arrange({"connect 0", "spi_init"});

    TWI_CHECK(s.run("spi_send 01 02") == ExecStatus::Ok);
    TWI_CHECK(s.run("spi_recv 2") == ExecStatus::Ok);
    TWI_CHECK(s.run("spi_xfer aa bb") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("AA BB") != std::string::npos);

    TWI_CHECK(s.run("spi_send") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_recv") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_recv 0") == ExecStatus::Failed);
    TWI_CHECK(s.run("spi_status") == ExecStatus::Ok);
}

void testGpioCommands() {
    Session s;
    s.arrange({"connect 0", "gpio_init 0 out"});

    TWI_CHECK(s.ctx.device.getDeviceMode() == FTDevice::Mode::GPIO);
    TWI_CHECK(s.ctx.device.gpioInitialized());
    TWI_CHECK(s.ctx.device.gpioDirections()[0] == GPIO_OUTPUT);
    TWI_CHECK(s.ctx.device.gpioDirections()[1] == GPIO_INPUT);

    TWI_CHECK(s.run("gpio_write 0 1") == ExecStatus::Ok);
    TWI_CHECK(s.run("gpio_read 0") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("P0 = 1") != std::string::npos);

    // Запись во вход обязана отказывать до обращения к железу
    TWI_CHECK(s.run("gpio_write 1 1") == ExecStatus::Failed);
    TWI_CHECK(s.last.err.find("input") != std::string::npos);

    // Слияние: P0 сохраняет направление out
    s.arrange({"gpio_init 1 out"});
    TWI_CHECK(s.ctx.device.gpioDirections()[0] == GPIO_OUTPUT);
    TWI_CHECK(s.ctx.device.gpioDirections()[1] == GPIO_OUTPUT);

    // Позиционная форма заменяет все направления
    s.arrange({"gpio_init in in in in"});
    TWI_CHECK(s.ctx.device.gpioDirections()[0] == GPIO_INPUT);
    TWI_CHECK(s.ctx.device.gpioDirections()[1] == GPIO_INPUT);

    TWI_CHECK(s.run("gpio_read 99") == ExecStatus::Failed);
    TWI_CHECK(s.run("gpio_write 0") == ExecStatus::Failed);
    TWI_CHECK(s.run("gpio_write 0 5") == ExecStatus::Failed);
    TWI_CHECK(s.run("gpio_init 1") == ExecStatus::Failed);
    TWI_CHECK(s.run("gpio_status") == ExecStatus::Ok);
}

// В mock-режиме P2/P3 нельзя вести как выход; предупреждение должно быть,
// но сама инициализация — успешной.
void testGpioUnsupportedOutputWarning() {
    Session s;
    s.arrange({"connect 0"});

    TWI_CHECK(s.run("gpio_init 2 out") == ExecStatus::Ok);
    TWI_CHECK(s.last.err.find("Warning") != std::string::npos);
    TWI_CHECK(s.run("gpio_write 2 1") == ExecStatus::Failed);
}

void testClockCommand() {
    Session s;
    s.arrange({"connect 0"});

    TWI_CHECK(s.run("clock") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("60 MHz") != std::string::npos);
    TWI_CHECK(s.run("clock 24") == ExecStatus::Ok);
    TWI_CHECK(s.run("clock") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("24 MHz") != std::string::npos);
    TWI_CHECK(s.run("clock 33") == ExecStatus::Failed);
}

void testCoreCommands() {
    Session s;

    TWI_CHECK(s.run("help") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("i2c_scan") != std::string::npos);
    TWI_CHECK(s.run("help i2c_scan") == ExecStatus::Ok);
    TWI_CHECK(s.run("help nonexistent") == ExecStatus::Failed);

    TWI_CHECK(!s.ctx.shouldExit);
    TWI_CHECK(s.run("exit") == ExecStatus::Ok);
    TWI_CHECK(s.ctx.shouldExit);

    s.ctx.shouldExit = false;
    TWI_CHECK(s.run("quit") == ExecStatus::Ok);
    TWI_CHECK(s.ctx.shouldExit);

    TWI_CHECK(s.run("status") == ExecStatus::Ok);
    TWI_CHECK(s.run("devices") == ExecStatus::Ok);
}

void testStatusReportsGpioConfig() {
    Session s;
    s.arrange({"connect 0", "gpio_init 0 out"});

    TWI_CHECK(s.run("status") == ExecStatus::Ok);
    TWI_CHECK(s.last.out.find("GPIO config: P0=out") != std::string::npos);
    TWI_CHECK(s.last.out.find("Device mode: GPIO") != std::string::npos);
}

} // namespace

int main() {
    testConnectLifecycle();
    testCommandsRequireConnection();
    testBadArgumentsFailWithoutCrashing();
    testOutOfRangeValuesRejected();
    testDiagnosticsGoToStderr();
    testModeEnforcement();
    testI2cDataPath();
    testSpiInitArgumentHandling();
    testSpiDataPath();
    testGpioCommands();
    testGpioUnsupportedOutputWarning();
    testClockCommand();
    testCoreCommands();
    testStatusReportsGpioConfig();
    return testing::summarize("test_commands");
}

#endif // TWI_MOCK_FT4222
