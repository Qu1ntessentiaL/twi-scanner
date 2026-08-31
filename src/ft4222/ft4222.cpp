#include "ft4222.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <sstream>

/**
 * @brief Внутренняя структура для сокрытия данных устройства (Pimpl идиома)
 *
 * Содержит все низкоуровневые хэндлы и состояние устройства.
 * Изоляция позволяет менять реализацию без изменения публичного интерфейса.
 */
struct FTDevice::Impl {
    FT_HANDLE ftHandle = nullptr;             ///< Хэндл открытого FTDI-устройства
    FT4222_ClockRate clockRate = SYS_CLK_60;  ///< Текущая системная частота
    Mode currentMode = Mode::Unknown;         ///< Текущий режим работы
    bool isFt4222 = false;                    ///< Флаг, что это именно FT4222
    bool gpioReady = false;                   ///< initGPIO завершился успешно
    std::array<GPIO_Dir, 4> gpioDirs = {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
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

// DeviceEnumerator

namespace {

bool isFt4222Type(const FT_DEVICE type) {
    return type == FT_DEVICE_4222H_0 ||   // режим 0
           type == FT_DEVICE_4222H_1_2 || // режим 1 или 2
           type == FT_DEVICE_4222H_3;     // режим 3
}

const char *ft4222StatusHint(const FT4222_STATUS status) {
    switch (status) {
    case FT4222_GPIO_WRITE_NOT_SUPPORTED:
        return " (pin is configured as input — use gpio_init to set it as out)";
    case FT4222_GPIO_NOT_SUPPORTED_IN_THIS_MODE:
        return " (chip is not in GPIO mode — run gpio_init)";
    case FT4222_GPIO_EXCEEDED_MAX_PORTNUM:
        return " (valid ports are 0–3)";
    case FT4222_IS_NOT_I2C_MODE:
        return " (not in I2C mode — run i2c_init)";
    case FT4222_IS_NOT_SPI_MODE:
        return " (not in SPI mode — run spi_init)";
    default:
        return "";
    }
}

void checkFT4222Status(const FT4222_STATUS status, const std::string &operation) {
    if (status != FT4222_OK) {
        std::ostringstream oss;
        oss << operation << " failed with FT4222_STATUS: " << status << ft4222StatusHint(status);
        throw std::runtime_error(oss.str());
    }
}

void checkFTStatus(const FT_STATUS status, const std::string &operation) {
    if (status != FT_OK)
        throw FtException(operation + " failed", status);
}

/**
 * @brief Убедиться, что за хэндлом стоит FT4222
 * @throw FtException При ошибке запроса информации об устройстве
 * @throw std::runtime_error Если устройство другого типа
 */
void verifyFt4222(const FT_HANDLE handle) {
    FT_DEVICE deviceType = FT_DEVICE_UNKNOWN;
    DWORD deviceId = 0;
    char serialNumber[16] = {};
    char description[64] = {};

    const FT_STATUS status =
        FT_GetDeviceInfo(handle, &deviceType, &deviceId, serialNumber, description, nullptr);
    checkFTStatus(status, "FT_GetDeviceInfo");

    if (!isFt4222Type(deviceType)) {
        throw std::runtime_error("Device is not FT4222 (type=" + std::to_string(deviceType) +
                                 ", description='" + std::string(description) + "')");
    }
}

} // namespace

/**
 * @brief Получить список всех подключенных FT4222-устройств
 * @return Вектор с информацией о каждом устройстве
 * @throw FtException При ошибке получения списка устройств
 */
std::vector<DeviceInfo> DeviceEnumerator::listDevices() {
    DWORD numDevices = 0;
    checkFTStatus(FT_CreateDeviceInfoList(&numDevices), "FT_CreateDeviceInfoList");

    if (numDevices == 0)
        return {};

    std::vector<FT_DEVICE_LIST_INFO_NODE> devices(numDevices);
    checkFTStatus(FT_GetDeviceInfoList(devices.data(), &numDevices), "FT_GetDeviceInfoList");

    // numDevices может уменьшиться, если устройство отключили между вызовами
    devices.resize(std::min<size_t>(numDevices, devices.size()));

    std::vector<DeviceInfo> out;
    for (size_t i = 0; i < devices.size(); ++i) {
        if (!isFt4222Type(devices[i].Type))
            continue;

        DeviceInfo di;
        di.index = static_cast<uint32_t>(i);
        di.serial = devices[i].SerialNumber;
        di.description = devices[i].Description;
        di.locationId = devices[i].LocId;
        di.flags = devices[i].Flags;
        out.push_back(di);
    }

    return out;
}

void DeviceEnumerator::printDevices() {
    const auto devices = listDevices();

    if (devices.empty()) {
        std::cout << "No FT4222 devices found\n";
        return;
    }

    std::cout << "FT4222 devices found: " << devices.size() << "\n";

    for (const auto &dev : devices) {
        std::cout << "\n"
                  << "Index      : " << dev.index << "\n"
                  << "Serial     : " << dev.serial << "\n"
                  << "Description: " << dev.description << "\n"
                  << "LocationId : " << dev.locationId << "\n";
    }
}

// Конструкторы и деструктор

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

// Основные операции с устройством

void FTDevice::open(const uint32_t index) {
    if (!pimpl)
        pimpl = std::make_unique<Impl>();
    if (isOpen())
        throw std::runtime_error("Device is already open");

    FT_HANDLE handle = nullptr;
    checkFTStatus(FT_Open(static_cast<int>(index), &handle), "FT_Open");

    // Хэндл принадлежит этой функции до момента публикации в pimpl:
    // при любой ошибке его нужно закрыть, иначе он утечёт.
    try {
        verifyFt4222(handle);
    } catch (...) {
        FT_Close(handle);
        throw;
    }

    pimpl->ftHandle = handle;
    pimpl->isFt4222 = true;
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;

    log("Device opened index=" + std::to_string(index) + " " + getVersionString());
}

void FTDevice::openBySerial(const std::string &serialNumber) {
    if (!pimpl)
        pimpl = std::make_unique<Impl>();
    if (isOpen())
        throw std::runtime_error("Device is already open");

    FT_HANDLE handle = nullptr;
    const FT_STATUS status = FT_OpenEx(const_cast<char *>(serialNumber.c_str()),
                                       FT_OPEN_BY_SERIAL_NUMBER, &handle);
    checkFTStatus(status, "FT_OpenEx by serial");

    try {
        verifyFt4222(handle);
    } catch (...) {
        FT_Close(handle);
        throw;
    }

    pimpl->ftHandle = handle;
    pimpl->isFt4222 = true;
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;

    log("Device opened serial=" + serialNumber + " " + getVersionString());
}

void FTDevice::close() noexcept {
    if (!pimpl || !pimpl->ftHandle)
        return;

    if (pimpl->isFt4222)
        FT4222_UnInitialize(pimpl->ftHandle);

    const FT_STATUS status = FT_Close(pimpl->ftHandle);

    pimpl->ftHandle = nullptr;
    pimpl->currentMode = Mode::Unknown;
    pimpl->isFt4222 = false;
    pimpl->gpioReady = false;

    if (m_logger) {
        // Логгер может бросить исключение, а close() объявлен noexcept
        try {
            if (status != FT_OK)
                log("FT_Close failed with status: " + std::to_string(status));
            else
                log("Device closed");
        } catch (...) {
        }
    }
}

bool FTDevice::isOpen() const noexcept {
    return pimpl && pimpl->ftHandle != nullptr && pimpl->isFt4222;
}

namespace {

/**
 * @brief Проверить номер вывода GPIO
 * @throw std::runtime_error Если номер вне 0..3
 */
int checkedGpioPort(const GPIO_Port port) {
    const int p = static_cast<int>(port);
    if (p < 0 || p > 3)
        throw std::runtime_error("Invalid GPIO port " + std::to_string(p) +
                                 " (valid ports are 0-3)");
    return p;
}

} // namespace

void FTDevice::requireOpen() const {
    if (!isOpen())
        throw std::runtime_error("Device not open");
}

void FTDevice::leaveCurrentMode() {
    if (pimpl->currentMode == Mode::Unknown)
        return;

    FT4222_UnInitialize(pimpl->ftHandle);
    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
}

// I2C Master функции

void FTDevice::initI2CMaster(const I2CSpeed speed) {
    requireOpen();

    leaveCurrentMode();

    const FT4222_STATUS status =
        FT4222_I2CMaster_Init(pimpl->ftHandle, static_cast<uint32>(speed));
    checkFT4222Status(status, "FT4222_I2CMaster_Init");

    pimpl->currentMode = Mode::I2C_Master;

    log("I2C Master initialized at " + std::to_string(static_cast<int>(speed)) + " kbps");
}

void FTDevice::i2cMasterWrite(const uint8_t deviceAddress, const std::vector<uint8_t> &data,
                              const I2CFlag flag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    if (data.empty())
        return;

    uint16 bytesWritten = 0;
    const FT4222_STATUS status = FT4222_I2CMaster_WriteEx(
        pimpl->ftHandle, deviceAddress, static_cast<uint8>(flag),
        const_cast<uint8 *>(data.data()), static_cast<uint16>(data.size()), &bytesWritten);

    checkFT4222Status(status, "FT4222_I2CMaster_WriteEx");

    if (bytesWritten != data.size()) {
        std::ostringstream oss;
        oss << "I2C Master Write incomplete. Written: " << bytesWritten << "/" << data.size()
            << " bytes";
        throw std::runtime_error(oss.str());
    }

    std::ostringstream oss;
    oss << "I2C Write to 0x" << std::hex << static_cast<int>(deviceAddress) << std::dec << ": "
        << bytesWritten << " bytes, flag=0x" << std::hex << static_cast<int>(flag);
    log(oss.str());
}

std::vector<uint8_t> FTDevice::i2cMasterRead(const uint8_t deviceAddress, const size_t bytesToRead,
                                             const I2CFlag flag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    if (bytesToRead == 0)
        return {};
    if (bytesToRead > std::numeric_limits<uint16>::max())
        throw std::runtime_error("I2C read size exceeds the 65535-byte transfer limit");

    std::vector<uint8_t> buffer(bytesToRead);
    uint16 bytesRead = 0;

    const FT4222_STATUS status =
        FT4222_I2CMaster_ReadEx(pimpl->ftHandle, deviceAddress, static_cast<uint8>(flag),
                                buffer.data(), static_cast<uint16>(bytesToRead), &bytesRead);

    checkFT4222Status(status, "FT4222_I2CMaster_ReadEx");

    if (bytesRead != bytesToRead) {
        buffer.resize(bytesRead);
        log("I2C Read incomplete: " + std::to_string(bytesRead) + "/" +
            std::to_string(bytesToRead) + " bytes");
    }

    std::ostringstream oss;
    oss << "I2C Read from 0x" << std::hex << static_cast<int>(deviceAddress) << std::dec << ": "
        << bytesRead << " bytes, flag=0x" << std::hex << static_cast<int>(flag);
    log(oss.str());

    return buffer;
}

uint8_t FTDevice::i2cMasterGetStatus() const {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    uint8 status = 0;
    checkFT4222Status(FT4222_I2CMaster_GetStatus(pimpl->ftHandle, &status),
                      "FT4222_I2CMaster_GetStatus");

    return status;
}

void FTDevice::i2cMasterResetBus() {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    checkFT4222Status(FT4222_I2CMaster_ResetBus(pimpl->ftHandle), "FT4222_I2CMaster_ResetBus");

    log("I2C bus reset");
}

std::vector<uint8_t> FTDevice::scanI2CBus(uint8_t startAddress, uint8_t endAddress,
                                          const CancelCheck &cancelled, const I2CFlag flag) {
    requireOpen();
    if (pimpl->currentMode != Mode::I2C_Master)
        throw std::runtime_error("Device not in I2C Master mode");

    if (startAddress > endAddress)
        std::swap(startAddress, endAddress);

    std::vector<uint8_t> found;

    for (uint16_t addr = startAddress; addr <= endAddress; ++addr) {
        if (cancelled && cancelled()) {
            log("I2C scan cancelled at 0x" + std::to_string(addr));
            break;
        }

        uint8_t probe = 0;
        uint16 bytesRead = 0;
        uint8 controllerStatus = 0;

        // Читаем один байт: наличие устройства определяется флагами контроллера,
        // передача нулевой длины их не выставляет.
        FT4222_STATUS status =
            FT4222_I2CMaster_ReadEx(pimpl->ftHandle, static_cast<uint8>(addr),
                                    static_cast<uint8>(flag), &probe, 1, &bytesRead);

        if (status != FT4222_OK) {
            std::ostringstream oss;
            oss << "I2C scan read failed @0x" << std::hex << static_cast<int>(addr) << std::dec
                << " status=" << status;
            log(oss.str());
            continue;
        }

        status = FT4222_I2CMaster_GetStatus(pimpl->ftHandle, &controllerStatus);
        if (status != FT4222_OK) {
            std::ostringstream oss;
            oss << "I2C scan status failed @0x" << std::hex << static_cast<int>(addr) << std::dec
                << " status=" << status;
            log(oss.str());
            continue;
        }

        const bool addrNack = I2CM_ADDRESS_NACK(controllerStatus);
        const bool dataNack = I2CM_DATA_NACK(controllerStatus);

        std::ostringstream oss;
        if (!addrNack && !dataNack) {
            found.push_back(static_cast<uint8_t>(addr));
            oss << "I2C ACK @ 0x" << std::hex << static_cast<int>(addr);
        } else {
            oss << "I2C NACK @ 0x" << std::hex << static_cast<int>(addr) << " ctrl=0x"
                << static_cast<int>(controllerStatus);
        }
        log(oss.str());
    }

    log("I2C scan finished, found " + std::to_string(found.size()) + " device(s)");
    return found;
}

// SPI Master функции

void FTDevice::initSPIMaster(const FT4222_SPIMode mode, const SPIClockDivider clockDiv,
                             const FT4222_SPICPOL polarity, const FT4222_SPICPHA phase) {
    requireOpen();

    leaveCurrentMode();

    const FT4222_STATUS status =
        FT4222_SPIMaster_Init(pimpl->ftHandle, mode, static_cast<FT4222_SPIClock>(clockDiv),
                              polarity, phase, 0x01); // ssoMap: активен только CS0
    checkFT4222Status(status, "FT4222_SPIMaster_Init");

    pimpl->currentMode = Mode::SPI_Master;
    log("SPI Master initialized");
}

std::vector<uint8_t> FTDevice::spiMasterSingleRead(const size_t bytesToRead,
                                                   const bool endTransaction) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");

    if (bytesToRead == 0)
        return {};
    if (bytesToRead > std::numeric_limits<uint16>::max())
        throw std::runtime_error("SPI read size exceeds the 65535-byte transfer limit");

    std::vector<uint8_t> buffer(bytesToRead);
    uint16 bytesRead = 0;

    const FT4222_STATUS status =
        FT4222_SPIMaster_SingleRead(pimpl->ftHandle, buffer.data(),
                                    static_cast<uint16>(bytesToRead), &bytesRead,
                                    endTransaction ? TRUE : FALSE);
    checkFT4222Status(status, "FT4222_SPIMaster_SingleRead");

    if (bytesRead != bytesToRead)
        buffer.resize(bytesRead);

    log("SPI SingleRead: " + std::to_string(bytesRead) + " bytes");
    return buffer;
}

void FTDevice::spiMasterSingleWrite(const std::vector<uint8_t> &data, const bool endTransaction) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");

    if (data.empty())
        return;
    if (data.size() > std::numeric_limits<uint16>::max())
        throw std::runtime_error("SPI write size exceeds the 65535-byte transfer limit");

    uint16 bytesWritten = 0;
    const FT4222_STATUS status = FT4222_SPIMaster_SingleWrite(
        pimpl->ftHandle, const_cast<uint8 *>(data.data()), static_cast<uint16>(data.size()),
        &bytesWritten, endTransaction ? TRUE : FALSE);
    checkFT4222Status(status, "FT4222_SPIMaster_SingleWrite");

    if (bytesWritten != data.size()) {
        throw std::runtime_error("SPI Write incomplete: " + std::to_string(bytesWritten) + "/" +
                                 std::to_string(data.size()) + " bytes");
    }

    log("SPI SingleWrite: " + std::to_string(bytesWritten) + " bytes");
}

std::vector<uint8_t> FTDevice::spiMasterSingleReadWrite(const std::vector<uint8_t> &writeData,
                                                        const bool endTransaction) {
    requireOpen();
    if (pimpl->currentMode != Mode::SPI_Master)
        throw std::runtime_error("Device not in SPI Master mode");

    if (writeData.empty())
        return {};
    if (writeData.size() > std::numeric_limits<uint16>::max())
        throw std::runtime_error("SPI transfer size exceeds the 65535-byte transfer limit");

    std::vector<uint8_t> readBuffer(writeData.size());
    uint16 bytesTransferred = 0;

    const FT4222_STATUS status = FT4222_SPIMaster_SingleReadWrite(
        pimpl->ftHandle, readBuffer.data(), const_cast<uint8 *>(writeData.data()),
        static_cast<uint16>(writeData.size()), &bytesTransferred,
        endTransaction ? TRUE : FALSE);
    checkFT4222Status(status, "FT4222_SPIMaster_SingleReadWrite");

    if (bytesTransferred != writeData.size())
        readBuffer.resize(bytesTransferred);

    log("SPI SingleReadWrite: " + std::to_string(bytesTransferred) + " bytes");
    return readBuffer;
}

// GPIO функции

void FTDevice::initGPIO(const std::array<GPIO_Dir, 4> &directions) {
    requireOpen();

    leaveCurrentMode();

    GPIO_Dir dirs[4] = {directions[0], directions[1], directions[2], directions[3]};
    checkFT4222Status(FT4222_GPIO_Init(pimpl->ftHandle, dirs), "FT4222_GPIO_Init");

    pimpl->currentMode = Mode::GPIO;
    pimpl->gpioDirs = directions;
    pimpl->gpioReady = true;
    log("GPIO initialized");
}

bool FTDevice::readGPIO(const GPIO_Port port) {
    requireOpen();
    checkedGpioPort(port);

    BOOL value = FALSE;
    checkFT4222Status(FT4222_GPIO_Read(pimpl->ftHandle, port, &value), "FT4222_GPIO_Read");

    return value != FALSE;
}

void FTDevice::writeGPIO(const GPIO_Port port, const bool value) {
    requireOpen();
    const int p = checkedGpioPort(port);

    checkFT4222Status(FT4222_GPIO_Write(pimpl->ftHandle, port, value ? TRUE : FALSE),
                      "FT4222_GPIO_Write");

    log("GPIO Port" + std::to_string(p) + " set to " + (value ? "HIGH" : "LOW"));
}

bool FTDevice::gpioInitialized() const {
    return pimpl && pimpl->gpioReady;
}

std::array<GPIO_Dir, 4> FTDevice::gpioDirections() const {
    if (!pimpl)
        return {GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_INPUT};
    return pimpl->gpioDirs;
}

// Управление настройками устройства

void FTDevice::setClockRate(const FT4222_ClockRate clkRate) {
    requireOpen();

    checkFT4222Status(FT4222_SetClock(pimpl->ftHandle, clkRate), "FT4222_SetClock");

    pimpl->clockRate = clkRate;
    log("Clock rate set to " + std::to_string(static_cast<int>(clkRate)));
}

FT4222_ClockRate FTDevice::getClockRate() const {
    if (!isOpen())
        return SYS_CLK_60;

    return pimpl->clockRate;
}

void FTDevice::resetChip() {
    requireOpen();

    checkFT4222Status(FT4222_ChipReset(pimpl->ftHandle), "FT4222_ChipReset");

    pimpl->currentMode = Mode::Unknown;
    pimpl->gpioReady = false;
    log("Chip reset");
}

// Получение информации об устройстве

std::string FTDevice::getVersionString() const {
    if (!isOpen())
        return "";

    FT4222_Version version;
    if (FT4222_GetVersion(pimpl->ftHandle, &version) != FT4222_OK)
        return "";

    std::ostringstream oss;
    oss << "Chip: 0x" << std::hex << version.chipVersion << ", Lib: 0x" << version.dllVersion;
    return oss.str();
}

FTDevice::Mode FTDevice::getDeviceMode() const {
    return pimpl ? pimpl->currentMode : Mode::Unknown;
}

uint8_t FTDevice::getChipMode() const {
    if (!isOpen())
        return 0;

    uint8 chipMode = 0;
    if (FT4222_GetChipMode(pimpl->ftHandle, &chipMode) != FT4222_OK)
        return 0;

    return chipMode;
}

std::string FTDevice::getChipModeDescription() const {
    const uint8_t raw = getChipMode();
    const uint8_t mode = raw & 0x03;
    std::ostringstream oss;
    oss << "chip mode " << static_cast<int>(mode) << " (raw 0x" << std::hex
        << static_cast<int>(raw) << std::dec << ")";
    switch (mode) {
    case 0:
        oss << " — all four pins can be GPIO";
        break;
    case 1:
        oss << " — GPIO0/GPIO1 only; GPIO2/GPIO3 are I2C/SPI";
        break;
    case 2:
        oss << " — GPIO0/GPIO1; GPIO2/GPIO3 often I2C";
        break;
    default:
        oss << " — check FT4222H datasheet for pin mux";
        break;
    }
    return oss.str();
}

bool FTDevice::gpioPortSupportsOutput(const GPIO_Port port) const {
    const int p = static_cast<int>(port);
    if (p < 0 || p > 3)
        return false;
    if (p <= 1)
        return true;
    return (getChipMode() & 0x03) == 0;
}

void FTDevice::log(const std::string &s) const {
    if (m_logger)
        m_logger(s);
}
