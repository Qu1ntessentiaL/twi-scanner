#pragma once

#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "context/AppContext.hpp"

/**
 * @brief Обработчик команды CLI
 *
 * @note Возвращает true при успешном выполнении и false при любой ошибке.
 *       Код возврата определяет статус выхода в пакетном режиме, поэтому
 *       обработчик обязан сообщать о неудаче, а не только печатать сообщение.
 */
using CommandFn = std::function<bool(AppContext &, std::istringstream &)>;

/**
 * @brief Итог выполнения строки команды
 */
enum class ExecStatus {
    Ok,             ///< Команда найдена и завершилась успешно
    Empty,          ///< Пустая строка, действий не выполнялось
    UnknownCommand, ///< Команда не зарегистрирована
    Failed          ///< Команда найдена, но завершилась с ошибкой
};

/**
 * @brief Проверить, что итог выполнения не является ошибкой
 */
inline bool isSuccess(const ExecStatus status) {
    return status == ExecStatus::Ok || status == ExecStatus::Empty;
}

/**
 * @brief Реестр команд CLI с разбором имени команды из строки
 *
 * @note Команды хранятся в отсортированном виде, чтобы справка и
 *       автодополнение имели стабильный порядок.
 */
class CommandRouter {
public:
    /**
     * @brief Зарегистрировать команду
     * @param name Имя команды
     * @param fn Обработчик
     * @param desc Описание для справки
     * @throw std::logic_error Если команда с таким именем уже зарегистрирована
     */
    void registerCommand(const std::string &name, CommandFn fn, const std::string &desc = "");

    /**
     * @brief Разобрать строку, найти команду и выполнить её
     * @param ctx Состояние приложения
     * @param line Строка целиком, включая имя команды и аргументы
     * @return Итог выполнения
     *
     * @note Исключения обработчика перехватываются и превращаются в
     *       ExecStatus::Failed: одиночная некорректная команда не должна
     *       завершать процесс.
     */
    ExecStatus execute(AppContext &ctx, const std::string &line) const;

    /**
     * @brief Получить список команд с описаниями, отсортированный по имени
     */
    std::vector<std::pair<std::string, std::string>> listCommands() const;

    /**
     * @brief Получить имена команд, начинающиеся с указанного префикса
     * @param prefix Префикс (может быть пустым — тогда возвращаются все команды)
     */
    std::vector<std::string> completions(const std::string &prefix) const;

    /**
     * @brief Найти описание команды
     * @return Указатель на описание или nullptr, если команда не найдена
     */
    const std::string *findDescription(const std::string &name) const;

private:
    struct CommandEntry {
        CommandFn fn;
        std::string desc;
    };

    std::map<std::string, CommandEntry> m_commands;
};
