// Заглушка бэкенда FT4222 для CI и сборок без LibFT4222 (без доступа к железу).
//
// Поведение намеренно повторяет контракт настоящего бэкенда: те же проверки
// режима, диапазонов и состояния, чтобы тесты команд ловили те же ошибки.

#include "ft4222.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <sstream>

struct FTDevice::Impl {
    bool open = false;
    std::string serial;
    FT4222_ClockRate clockRate = SYS_CLK_60;
    Mode currentMode = Mode::Unknown;
    bool gpioReady = false;
    std::array<GPIO_Dir, 4> gpioDirs = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
    bool gpioLevels[4] = {};
};

const char *toString(const FTDevice::Mode mode) {
    switch (mode) {
    case FTDevice::Mode::I2C_Master:
        return "I2C";
    case FTDevice::Mode::SPI_Master:
        return "SPI";
    case FTDevice::Mode::GPIO:
        return "GPIO";
    case FTDevice::Mode::Unknown:
        break;
    }
    return "not initialized";
}

std::vector<DeviceInfo> DeviceEnumerator::listDevices() {
    DeviceInfo mock;
    mock.index = 0;
    mock.serial = "MOCK0001";
    mock.description = "FT4222 mock device (no LibFT4222)";
    mock.locationId = 0;
    mock.flags = 0;
    return {mock};
}

void DeviceEnumerator::printDevices() {
    std::cout << "Mock mode: LibFT4222 is not linked. Showing a placeholder device.\n"
              << "Install FTDI LibFT4222 for real hardware (see README).\n";

    for (const auto &dev : listDevices()) {
        std::cout << "\n"
                  << "Index      : " << dev.index << "\n"
                  << "Serial     : " << dev.serial << "\n"
                  << "Description: " << dev.description << "\n"
                  << "LocationId : " << dev.locationId << "\n";
    }
}

FTDevice::FTDevice(FTDevice &&other) noexcept
    : pimpl(std::move(other.pimpl)), m_logger(std::move(other.m_logger)) {}

FTDevice &FTDevice::operator=(FTDevice &&other) noexcept {
    if (this != &other) {
        close();
        pimpl = std::move(other.pimpl);
        m_logger = std::move(other.m_logger);
    }
    return *this;
}

FTDevice::FTDevice(const uint32_t index, Logger logger)
    : pimpl(std::make_unique<Impl>()), m_logger(std::move(logger)) {
    if (index != std::numeric_limits<uint32_t>::max())
        open(index);
}

FTDevice::FTDevice(const std::string &serialNumber, Logger logger)
    : pimpl(std::make_unique<Impl>()), m_logger(std::move(logger)) {
    openBySerial(serialNumber);
}

FTDevice::~FTDevice() {
    close();
}

void FTDevice::setLogger(Logger logger) {
    m_logger = std::move(logger);
}

void FTDevice::open(const uint32_t index) {
    if (!pimpl)
        pimpl = std::make_unique<Impl>();
    if (isOpen())
        throw std::runtime_error("Device is already open");

    // Единственное поддерживаемое заглушкой устройство — из listDevices()
    if (index != 0)
        throw std::runtime_error("Mock backend exposes a single device at index 0");

    pimpl->open = true;
    pimpl->serial.clear();
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
    log("Mock device opened index=" + std::to_string(index));
}

void FTDevice::openBySerial(const std::string &serialNumber) {
    if (!pimpl)
        pimpl = std::make_unique<Impl>();
    if (isOpen())
        throw std::runtime_error("Device is already open");

    if (serialNumber != "MOCK0001")
        throw std::runtime_error("Mock backend only knows serial MOCK0001");

    pimpl->open = true;
    pimpl->serial = serialNumber;
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
    log("Mock device opened serial=" + serialNumber);
}

void FTDevice::close() noexcept {
    if (!pimpl || !pimpl->open)
        return;

    pimpl->open = false;
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;

    if (m_logger) {
        try {
            log("Mock device closed");
        } catch (...) {
        }
    }
}

bool FTDevice::isOpen() const noexcept {
    return pimpl && pimpl->open;
}

void FTDevice::requireOpen() const {
    if (!isOpen())
        throw std::runtime_error("Device not open");
}

void FTDevice::leaveCurrentMode() {
    if (pimpl->currentMode == Mode::Unknown)
        return;

    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
}

namespace {

int checkedGpioPort(const GPIO_Port port) {
    const int p = static_cast<int>(port);
    if (p < 0 || p > 3)
        throw std::runtime_error("Invalid GPIO port " + std::to_string(p) +
                                 " (valid ports are 0-3)");
    return p;
}

} // namespace

void FTDevice::initI2CMaster(const I2CSpeed speed) {
    requireOpen();
    leaveCurrentMode();
    pimpl->currentMode = Mode::I2C_Master;
    log("Mock I2C init " + std::to_string(static_cast<int>(speed)) + " kbps");
}

void FTDevice::i2cMasterWrite(const uint8_t deviceAddress, const std::vector<uint8_t> &data,
                              const I2CFlag flag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");
    if (data.empty())
        return;

    std::ostringstream oss;
    oss << "Mock I2C write addr=0x" << std::hex << static_cast<int>(deviceAddress)
        << " flag=0x" << static_cast<int>(flag) << std::dec << " len=" << data.size();
    log(oss.str());
}

std::vector<uint8_t> FTDevice::i2cMasterRead(const uint8_t deviceAddress, const size_t bytesToRead,
                                             const I2CFlag flag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");
    if (bytesToRead == 0)
        return {};
    if (bytesToRead > std::numeric_limits<uint16_t>::max())
        throw std::runtime_error("I2C read size exceeds the 65535-byte transfer limit");

    std::ostringstream oss;
    oss << "Mock I2C read addr=0x" << std::hex << static_cast<int>(deviceAddress) << " flag=0x"
        << static_cast<int>(flag) << std::dec << " len=" << bytesToRead;
    log(oss.str());

    return std::vector<uint8_t>(bytesToRead, 0);
}

uint8_t FTDevice::i2cMasterGetStatus() const {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");
    return 0;
}

void FTDevice::i2cMasterResetBus() {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");
    log("Mock I2C bus reset");
}

std::vector<uint8_t> FTDevice::scanI2CBus(uint8_t startAddress, uint8_t endAddress,
                                          const CancelCheck &cancelled, const I2CFlag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    if (startAddress > endAddress)
        std::swap(startAddress, endAddress);

    for (uint16_t addr = startAddress; addr <= endAddress; ++addr) {
        if (cancelled && cancelled()) {
            log("Mock I2C scan cancelled");
            break;
        }
    }

    log("Mock I2C scan (no devices)");
    return {};
}

void FTDevice::initSPIMaster(FT4222_SPIMode, SPIClockDivider, FT4222_SPICPOL, FT4222_SPICPHA) {
    requireOpen();
    leaveCurrentMode();
    pimpl->currentMode = Mode::SPI_Master;
    log("Mock SPI initialized");
}

std::vector<uint8_t> FTDevice::spiMasterSingleRead(const size_t bytesToRead, bool) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");
    if (bytesToRead > std::numeric_limits<uint16_t>::max())
        throw std::runtime_error("SPI read size exceeds the 65535-byte transfer limit");
    return std::vector<uint8_t>(bytesToRead, 0);
}

void FTDevice::spiMasterSingleWrite(const std::vector<uint8_t> &data, bool) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");
    if (data.size() > std::numeric_limits<uint16_t>::max())
        throw std::runtime_error("SPI write size exceeds the 65535-byte transfer limit");
    log("Mock SPI write " + std::to_string(data.size()) + " bytes");
}

std::vector<uint8_t> FTDevice::spiMasterSingleReadWrite(const std::vector<uint8_t> &writeData,
                                                        bool) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");
    if (writeData.size() > std::numeric_limits<uint16_t>::max())
        throw std::runtime_error("SPI transfer size exceeds the 65535-byte transfer limit");

    // Заглушка возвращает эхо переданных данных: это делает spi_xfer наблюдаемым в тестах
    return writeData;
}

void FTDevice::initGPIO(const std::array<GPIO_Dir, 4> &directions) {
    requireOpen();
    leaveCurrentMode();
    pimpl->currentMode = Mode::GPIO;
    pimpl->gpioDirs = directions;
    pimpl->gpioReady = true;
    log("Mock GPIO initialized");
}

bool FTDevice::readGPIO(const GPIO_Port port) {
    requireOpen();
    const int p = checkedGpioPort(port);
    if (pimpl->currentMode != Mode::GPIO)
        throw std::runtime_error("Device not in GPIO mode");
    return pimpl->gpioLevels[p];
}

void FTDevice::writeGPIO(const GPIO_Port port, const bool value) {
    requireOpen();
    const int p = checkedGpioPort(port);
    if (pimpl->currentMode != Mode::GPIO)
        throw std::runtime_error("Device not in GPIO mode");
    if (pimpl->gpioDirs[static_cast<size_t>(p)] != GPIO_OUTPUT)
        throw std::runtime_error("GPIO write not supported: pin is configured as input");
    pimpl->gpioLevels[p] = value;
}

bool FTDevice::gpioInitialized() const {
    return pimpl && pimpl->gpioReady;
}

std::array<GPIO_Dir, 4> FTDevice::gpioDirections() const {
    if (!pimpl)
        return {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
    return pimpl->gpioDirs;
}

void FTDevice::setClockRate(const FT4222_ClockRate clkRate) {
    requireOpen();
    pimpl->clockRate = clkRate;
    log("Mock clock rate set to " + std::to_string(static_cast<int>(clkRate)));
}

FT4222_ClockRate FTDevice::getClockRate() const {
    if (!isOpen())
        return SYS_CLK_60;
    return pimpl->clockRate;
}

void FTDevice::resetChip() {
    requireOpen();
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
    log("Mock chip reset");
}

std::string FTDevice::getVersionString() const {
    if (!isOpen())
        return "";
    return "Chip: mock, Lib: mock";
}

FTDevice::Mode FTDevice::getDeviceMode() const {
    return pimpl ? pimpl->currentMode : Mode::Unknown;
}

uint8_t FTDevice::getChipMode() const {
    // Заглушка имитирует наиболее распространённую аппаратную конфигурацию (режим 1)
    return isOpen() ? 1 : 0;
}

std::string FTDevice::getChipModeDescription() const {
    if (!isOpen())
        return "chip mode unavailable (device not open)";
    return "chip mode 1 (mock) — GPIO0/GPIO1 only; GPIO2/GPIO3 are I2C/SPI";
}

bool FTDevice::gpioPortSupportsOutput(const GPIO_Port port) const {
    const int p = static_cast<int>(port);
    return p >= 0 && p <= 1;
}

void FTDevice::log(const std::string &s) const {
    if (m_logger)
        m_logger(s);
}
