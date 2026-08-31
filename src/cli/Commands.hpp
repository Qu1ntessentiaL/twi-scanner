#pragma once

#include "cli/CommandRouter.hpp"

/**
 * @brief Зарегистрировать встроенные команды (help, exit, quit, clear)
 * @param router Реестр команд; ссылка захватывается обработчиком help,
 *        поэтому реестр должен жить дольше зарегистрированных команд
 */
void registerCoreCommands(CommandRouter &router);

/** Команды подключения и общего состояния устройства */
void registerDeviceCommands(CommandRouter &router);

/** Команды режима I2C Master */
void registerI2cCommands(CommandRouter &router);

/** Команды режима SPI Master */
void registerSpiCommands(CommandRouter &router);

/** Команды режима GPIO */
void registerGpioCommands(CommandRouter &router);

/**
 * @brief Зарегистрировать полный набор команд CLI
 */
void registerAllCommands(CommandRouter &router);
