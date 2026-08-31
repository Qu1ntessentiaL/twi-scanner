#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef TWI_MOCK_FT4222
#include "ft4222/ft4222_types.hpp"
#else
#include "ftd2xx.h"
#include "libft4222.h"
#endif

/**
 * @brief Структура с информацией об обнаруженном FTDI-устройстве
 *
 * @note  Содержит основные идентификационные данные устройства, полученные
 *        при перечислении устройств через DeviceEnumerator.
 */
struct DeviceInfo {
    std::string serial;      ///< Серийный номер устройства
    std::string description; ///< Текстовое описание устройства
    uint32_t index;          ///< Индекс устройства в списке FTDI
    uint32_t locationId;     ///< Идентификатор местоположения устройства (Location ID)
    uint32_t flags;          ///< Флаги состояния устройства
};

/**
 * @brief Исключение для ошибок FTDI с сохранением кода статуса
 *
 * @note  Наследует от std::runtime_error и добавляет код ошибки FT_STATUS
 *        для детализации причины сбоя при работе с FTDI API.
 */
class FtException final : public std::runtime_error {
public:
    /**
     * @brief Конструктор исключения с сообщением и кодом ошибки
     * @param msg Текстовое описание ошибки
     * @param ftStatus Код ошибки FT_STATUS (по умолчанию FT_OK)
     */
    explicit FtException(const std::string &msg, const FT_STATUS ftStatus = FT_OK)
        : std::runtime_error(msg + " (FT_STATUS=" + std::to_string(ftStatus) + ")"),
          status(ftStatus) {}

    FT_STATUS status; ///< Код ошибки FT_STATUS
};

/**
 * @brief Флаги условий начала и окончания транзакции I2C
 *
 * @note  Значения соответствуют константам LibFT4222 для
 *        FT4222_I2CMaster_WriteEx / FT4222_I2CMaster_ReadEx. Транзакция без
 *        флага STOP оставляет шину удержанной, поэтому одиночные обмены
 *        должны использовать StartAndStop.
 */
enum class I2CFlag : uint8_t {
    None = 0x80,          ///< Без условий START/STOP (продолжение транзакции)
    Start = 0x02,         ///< Только START
    RepeatedStart = 0x03, ///< Повторный START
    Stop = 0x04,          ///< Только STOP
    StartAndStop = 0x06   ///< START и STOP — полная одиночная транзакция
};

/**
 * @brief Класс для поиска и перечисления FTDI-устройств в системе
 *
 * @note  Предоставляет статический метод для получения списка всех подключенных
 *        FTDI-устройств с фильтрацией по типу (только FT4222).
 */
class DeviceEnumerator {
public:
    /**
     * @brief Получить список всех FT4222-устройств в системе
     * @return Вектор структур DeviceInfo с информацией о каждом устройстве
     * @throw FtException При ошибке получения списка устройств
     */
    static std::vector<DeviceInfo> listDevices();

    /**
     * @brief Напечатать список устройств в стандартный вывод
     * @throw FtException При ошибке получения списка устройств
     */
    static void printDevices();
};

/**
 * @brief Основной класс для работы с FT4222
 *
 * @note  Реализует высокоуровневый интерфейс для работы с чипом FT4222H,
 *        поддерживающим режимы I2C Master, SPI Master и GPIO.
 *        Использует Pimpl идиому для сокрытия деталей реализации.
 *
 * @warning Класс не потокобезопасен. Один экземпляр должен использоваться
 *          из одного потока: базовый API D2XX сериализует доступ к устройству
 *          самостоятельно, а состояние режима здесь не защищено блокировками.
 */
class FTDevice {
public:
    /// Тип функции-логгера для вывода отладочной информации
    using Logger = std::function<void(const std::string &)>;

    /// Предикат отмены длительной операции: true означает «прервать»
    using CancelCheck = std::function<bool()>;

    /**
     * @brief Режимы работы FT4222
     *
     * @note  Определяет текущий активный режим работы устройства.
     *        Устройство может работать только в одном режиме одновременно.
     */
    enum class Mode {
        Unknown,    ///< Режим не определен или устройство не инициализировано
        SPI_Master, ///< Режим SPI ведущего (master)
        I2C_Master, ///< Режим I2C ведущего (master)
        GPIO        ///< Режим общего назначения ввода/вывода
    };

    /**
     * @brief Скорости шины I2C в килобитах в секунду
     *
     * @note  Стандартные скорости I2C шины. Реальная скорость может отличаться
     *        в зависимости от системной частоты FT4222.
     */
    enum class I2CSpeed {
        S100K = 100, ///< Стандартный режим 100 кбит/с
        S400K = 400, ///< Быстрый режим 400 кбит/с
        S1M = 1000   ///< Высокоскоростной режим 1000 кбит/с (1 Мбит/с)
    };

    /**
     * @brief Делители частоты для SPI
     *
     * @note  Определяют коэффициент деления системной частоты для генерации
     *        тактовой частоты SPI. Более высокие значения = более низкая скорость.
     */
    enum class SPIClockDivider {
        DIV_2 = CLK_DIV_2,     ///< Деление на 2
        DIV_4 = CLK_DIV_4,     ///< Деление на 4
        DIV_8 = CLK_DIV_8,     ///< Деление на 8
        DIV_16 = CLK_DIV_16,   ///< Деление на 16
        DIV_32 = CLK_DIV_32,   ///< Деление на 32
        DIV_64 = CLK_DIV_64,   ///< Деление на 64
        DIV_128 = CLK_DIV_128, ///< Деление на 128
        DIV_256 = CLK_DIV_256, ///< Деление на 256
        DIV_512 = CLK_DIV_512  ///< Деление на 512
    };

    FTDevice(const FTDevice &) = delete;
    FTDevice &operator=(const FTDevice &) = delete;

    FTDevice(FTDevice &&) noexcept;
    FTDevice &operator=(FTDevice &&) noexcept;

    /**
     * @brief Конструктор для открытия устройства по индексу
     * @param index Индекс устройства в списке (UINT32_MAX для отложенного открытия)
     * @param logger Функция для логирования (nullptr для отключения)
     */
    explicit FTDevice(uint32_t index = UINT32_MAX, Logger logger = nullptr);

    /**
     * @brief Конструктор для открытия устройства по серийному номеру
     * @param serialNumber Серийный номер устройства
     * @param logger Функция для логирования (nullptr для отключения)
     */
    explicit FTDevice(const std::string &serialNumber, Logger logger = nullptr);

    ~FTDevice();

    /**
     * @brief Задать или заменить функцию логирования
     * @param logger Функция логирования (nullptr отключает вывод)
     */
    void setLogger(Logger logger);

    // Основные операции с устройством

    /**
     * @brief Открыть устройство по индексу
     * @param index Индекс устройства в списке FTDI
     * @throw std::runtime_error Если устройство уже открыто или это не FT4222
     * @throw FtException При ошибке открытия устройства
     *
     * @note При любой ошибке хэндл закрывается, а объект остаётся в закрытом
     *       состоянии, пригодном для повторной попытки открытия.
     */
    void open(uint32_t index);

    /**
     * @brief Открыть устройство по серийному номеру
     * @param serialNumber Серийный номер устройства
     * @throw std::runtime_error Если устройство уже открыто или это не FT4222
     * @throw FtException При ошибке открытия устройства
     */
    void openBySerial(const std::string &serialNumber);

    /**
     * @brief Закрыть устройство и освободить ресурсы
     *
     * @note  Гарантированно не бросает исключений (noexcept).
     */
    void close() noexcept;

    /**
     * @brief Проверить, открыто ли устройство
     * @return true устройство открыто и готово к работе
     */
    bool isOpen() const noexcept;

    // Функции I2C Master режима

    /**
     * @brief Инициализировать устройство в режиме I2C Master
     * @param speed Скорость шины I2C
     * @throw std::runtime_error Если устройство не открыто или при ошибке инициализации
     */
    void initI2CMaster(I2CSpeed speed = I2CSpeed::S400K);

    /**
     * @brief Записать данные на шину I2C
     * @param deviceAddress 7-битный адрес устройства-получателя
     * @param data Данные для передачи
     * @param flag Условия START/STOP; по умолчанию полная транзакция
     * @throw std::runtime_error Если устройство не открыто или не в режиме I2C
     * @throw std::runtime_error При ошибке записи или неполной передаче
     */
    void i2cMasterWrite(uint8_t deviceAddress, const std::vector<uint8_t> &data,
                        I2CFlag flag = I2CFlag::StartAndStop);

    /**
     * @brief Прочитать данные с шины I2C
     * @param deviceAddress 7-битный адрес устройства-отправителя
     * @param bytesToRead Количество байт для чтения
     * @param flag Условия START/STOP; по умолчанию полная транзакция
     * @return Вектор прочитанных байт (может быть короче запрошенного)
     * @throw std::runtime_error Если устройство не открыто или не в режиме I2C
     * @throw std::runtime_error При ошибке чтения
     */
    std::vector<uint8_t> i2cMasterRead(uint8_t deviceAddress, size_t bytesToRead,
                                       I2CFlag flag = I2CFlag::StartAndStop);

    /**
     * @brief Получить статус контроллера I2C
     * @return Байт состояния контроллера I2C
     * @throw std::runtime_error Если устройство не открыто или не в режиме I2C
     */
    uint8_t i2cMasterGetStatus() const;

    /**
     * @brief Выполнить сброс шины I2C
     * @throw std::runtime_error Если устройство не открыто или не в режиме I2C
     */
    void i2cMasterResetBus();

    /**
     * @brief Просканировать шину I2C и вернуть адреса устройств, ответивших ACK
     * @param startAddress Первый проверяемый адрес (по умолчанию 0x03)
     * @param endAddress Последний проверяемый адрес (по умолчанию 0x77)
     * @param cancelled Предикат отмены; проверяется перед каждым адресом
     * @param flag Условия START/STOP для пробной транзакции
     * @return Вектор 7-битных адресов устройств, ответивших на запрос
     * @throw std::runtime_error Если устройство не открыто или не в режиме I2C
     *
     * @note Проба выполняется чтением одного байта: FT4222 сообщает о наличии
     *       устройства только через флаги ADDRESS_NACK/DATA_NACK контроллера,
     *       поэтому передача нулевой длины здесь неинформативна. Для устройств,
     *       чувствительных к операции чтения, диапазон следует сузить вручную.
     * @note Зарезервированные адреса (0x00–0x02 и 0x78–0x7F) по умолчанию
     *       не сканируются.
     */
    std::vector<uint8_t> scanI2CBus(uint8_t startAddress = 0x03, uint8_t endAddress = 0x77,
                                    const CancelCheck &cancelled = nullptr,
                                    I2CFlag flag = I2CFlag::StartAndStop);

    // Функции SPI Master режима

    /**
     * @brief Инициализировать устройство в режиме SPI Master
     * @param mode Режим работы SPI (одиночный/двойной/четверной)
     * @param clockDiv Делитель частоты SPI
     * @param polarity Полярность тактового сигнала
     * @param phase Фаза тактового сигнала
     * @throw std::runtime_error Если устройство не открыто
     */
    void initSPIMaster(FT4222_SPIMode mode = SPI_IO_SINGLE,
                       SPIClockDivider clockDiv = SPIClockDivider::DIV_512,
                       FT4222_SPICPOL polarity = CLK_IDLE_LOW,
                       FT4222_SPICPHA phase = CLK_LEADING);

    /**
     * @brief Прочитать данные через SPI (без одновременной записи)
     * @param bytesToRead Количество байт для чтения
     * @param endTransaction Завершить транзакцию (освободить CS)
     * @return Вектор прочитанных байт
     * @throw std::runtime_error Если устройство не открыто или не в режиме SPI
     */
    std::vector<uint8_t> spiMasterSingleRead(size_t bytesToRead, bool endTransaction = true);

    /**
     * @brief Записать данные через SPI (без одновременного чтения)
     * @param data Данные для записи
     * @param endTransaction Завершить транзакцию (освободить CS)
     * @throw std::runtime_error Если устройство не открыто или не в режиме SPI
     * @throw std::runtime_error При неполной записи
     */
    void spiMasterSingleWrite(const std::vector<uint8_t> &data, bool endTransaction = true);

    /**
     * @brief Одновременная запись и чтение через SPI (full-duplex)
     * @param writeData Данные для записи
     * @param endTransaction Завершить транзакцию (освободить CS)
     * @return Вектор прочитанных байт (того же размера, что и writeData)
     * @throw std::runtime_error Если устройство не открыто или не в режиме SPI
     */
    std::vector<uint8_t> spiMasterSingleReadWrite(const std::vector<uint8_t> &writeData,
                                                  bool endTransaction = true);

    // Функции GPIO режима

    /**
     * @brief Инициализировать GPIO выводы
     * @param directions Направления выводов P0..P3
     * @throw std::runtime_error Если устройство не открыто
     *
     * @note Успешно применённые направления запоминаются и доступны через
     *       gpioDirections(); при ошибке инициализации состояние не меняется.
     */
    void initGPIO(const std::array<GPIO_Dir, 4> &directions);

    /**
     * @brief Прочитать состояние GPIO вывода
     * @param port Номер вывода (0-3)
     * @return true если высокий уровень, false если низкий
     * @throw std::runtime_error Если устройство не открыто или номер вне 0..3
     */
    bool readGPIO(GPIO_Port port);

    /**
     * @brief Установить состояние GPIO вывода
     * @param port Номер вывода (0-3)
     * @param value true для высокого уровня, false для низкого
     * @throw std::runtime_error Если устройство не открыто или номер вне 0..3
     */
    void writeGPIO(GPIO_Port port, bool value);

    /**
     * @brief Были ли GPIO выводы инициализированы в текущем сеансе
     */
    bool gpioInitialized() const;

    /**
     * @brief Получить последние успешно применённые направления GPIO
     * @return Направления P0..P3; все входы, если initGPIO не вызывался
     */
    std::array<GPIO_Dir, 4> gpioDirections() const;

    // Управление настройками устройства

    /**
     * @brief Установить системную частоту FT4222
     * @param clkRate Значение частоты из FT4222_ClockRate
     * @throw std::runtime_error Если устройство не открыто
     */
    void setClockRate(FT4222_ClockRate clkRate);

    /**
     * @brief Получить текущую системную частоту FT4222
     * @return Текущая частота или SYS_CLK_60 если устройство не открыто
     */
    FT4222_ClockRate getClockRate() const;

    /**
     * @brief Выполнить программный сброс чипа
     * @throw std::runtime_error Если устройство не открыто
     *
     * @note Сбрасывает режим работы и конфигурацию GPIO.
     */
    void resetChip();

    // Получение информации об устройстве

    /**
     * @brief Получить строку с версиями чипа и библиотеки
     * @return Строка вида "Chip: 0xXXXX, Lib: 0xYYYY" или пустая строка
     */
    std::string getVersionString() const;

    /**
     * @brief Получить текущий режим работы устройства
     * @return Текущий режим или Mode::Unknown
     */
    Mode getDeviceMode() const;

    /**
     * @brief Получить режим работы чипа (конфигурацию выводов)
     * @return Байт режима чипа или 0 при ошибке
     */
    uint8_t getChipMode() const;

    /** Human-readable chip pin mode (from FT4222_GetChipMode). */
    std::string getChipModeDescription() const;

    /** Whether this GPIO port can be driven as output in the current chip configuration. */
    bool gpioPortSupportsOutput(GPIO_Port port) const;

private:
    // Структура для сокрытия деталей реализации (Pimpl идиома)
    struct Impl;
    std::unique_ptr<Impl> pimpl;
    Logger m_logger; ///< Функция для логирования (может быть nullptr)

    /**
     * @brief Убедиться, что устройство открыто
     * @throw std::runtime_error Если устройство закрыто
     */
    void requireOpen() const;

    /**
     * @brief Снять текущую инициализацию перед переходом в другой режим
     *
     * @note FT4222 допускает только один активный режим, поэтому переключение
     *       между I2C, SPI и GPIO требует предварительного FT4222_UnInitialize.
     */
    void leaveCurrentMode();

    /**
     * @brief Записать сообщение в лог
     * @param s Сообщение для логирования
     */
    void log(const std::string &s) const;
};

/**
 * @brief Человекочитаемое имя режима работы устройства
 */
const char *toString(FTDevice::Mode mode);
