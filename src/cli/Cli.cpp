#include "Cli.hpp"
#include "Commands.hpp"
#include "platform/Interrupt.hpp"

#include <iostream>
#include <string>
#include <vector>

#include <unistd.h> // isatty

#ifdef HAVE_READLINE
#include <cstdlib>
#include <cstring>
#include <readline/history.h>
#include <readline/readline.h>
#endif

#ifndef TWI_SCANNER_VERSION
#define TWI_SCANNER_VERSION "0.1"
#endif

namespace {

/// Максимальное число строк, сохраняемых в файле истории
constexpr int kHistoryLimit = 500;

bool stdinIsTerminal() {
    return isatty(STDIN_FILENO) != 0;
}

#ifdef HAVE_READLINE

/// Реестр команд для автодополнения: readline принимает только C-функции
const CommandRouter *g_completionRouter = nullptr;

std::string historyPath() {
    const char *home = std::getenv("HOME");
    return home ? std::string(home) + "/.twi-scanner_history" : ".twi-scanner_history";
}

/**
 * @brief Генератор совпадений имён команд для readline
 *
 * @note Возвращаемые строки освобождает readline, поэтому память выделяется
 *       через strdup, а не средствами C++.
 */
char *commandGenerator(const char *text, const int state) {
    static std::vector<std::string> matches;
    static size_t next = 0;

    if (state == 0) {
        matches = g_completionRouter ? g_completionRouter->completions(text)
                                     : std::vector<std::string>{};
        next = 0;
    }

    if (next >= matches.size())
        return nullptr;

    return strdup(matches[next++].c_str());
}

/**
 * @brief Автодополнение: имена команд в первом слове, иначе — ничего
 *
 * @note Дополнение имён файлов отключается: ни одна команда не принимает путь,
 *       поэтому предложения из текущего каталога только мешали бы.
 */
char **completionHook(const char *text, const int start, int) {
    rl_attempted_completion_over = 1;

    const bool firstWord =
        std::string(rl_line_buffer, static_cast<size_t>(start)).find_first_not_of(" \t") ==
        std::string::npos;

    return firstWord ? rl_completion_matches(text, &commandGenerator) : nullptr;
}

/// Владелец строки, выделенной readline через malloc
class ReadlineBuffer {
public:
    explicit ReadlineBuffer(char *p) : m_ptr(p) {}
    ~ReadlineBuffer() { std::free(m_ptr); }

    ReadlineBuffer(const ReadlineBuffer &) = delete;
    ReadlineBuffer &operator=(const ReadlineBuffer &) = delete;

    const char *get() const { return m_ptr; }
    explicit operator bool() const { return m_ptr != nullptr; }

private:
    char *m_ptr;
};

#endif // HAVE_READLINE

} // namespace

int Cli::run(int argc, char *argv[]) {
    std::vector<std::string> batchCommands;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--version" || arg == "-V") {
            std::cout << "twi-scanner " << TWI_SCANNER_VERSION << "\n";
            return ExitOk;
        }
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0], std::cout);
            return ExitOk;
        }
        if (arg == "--verbose" || arg == "-v") {
            m_ctx.verbose = true;
            continue;
        }
        if (arg == "-c" || arg == "--command") {
            if (i + 1 >= argc) {
                std::cerr << "Missing argument for " << arg << "\n";
                printUsage(argv[0], std::cerr);
                return ExitUsage;
            }
            batchCommands.emplace_back(argv[++i]);
            continue;
        }

        std::cerr << "Unknown option: " << arg << "\n";
        printUsage(argv[0], std::cerr);
        return ExitUsage;
    }

    if (m_ctx.verbose) {
        m_ctx.device.setLogger([](const std::string &msg) { std::cerr << "[dbg] " << msg << "\n"; });
    }

    registerAllCommands(m_router);
    interrupt::install();

    if (!batchCommands.empty())
        return runBatch(batchCommands);

    return runInteractive();
}

int Cli::runBatch(const std::vector<std::string> &commands) {
    for (const auto &line : commands) {
        if (interrupt::requested())
            return ExitInterrupted;

        if (!isSuccess(m_router.execute(m_ctx, line)))
            return ExitFailure;

        if (m_ctx.shouldExit)
            break;
    }

    return ExitOk;
}

int Cli::runInteractive() {
    const bool interactive = stdinIsTerminal();

    if (interactive) {
        std::cout << "FT4222 CLI. Type 'help'\n";
#ifdef TWI_MOCK_FT4222
        std::cout << "Note: built in mock mode (no LibFT4222). Hardware I/O is simulated.\n";
#endif
    }

#ifdef HAVE_READLINE
    if (interactive) {
        g_completionRouter = &m_router;
        rl_attempted_completion_function = &completionHook;
        using_history();
        stifle_history(kHistoryLimit);
        read_history(historyPath().c_str());
    }
#endif

    const int exitCode = commandLoop(interactive);

#ifdef HAVE_READLINE
    if (interactive) {
        // История пишется один раз на выходе, а не после каждой команды
        const std::string path = historyPath();
        write_history(path.c_str());
        history_truncate_file(path.c_str(), kHistoryLimit);
        g_completionRouter = nullptr;
    }
#endif

    return exitCode;
}

int Cli::commandLoop(const bool interactive) {
    int exitCode = ExitOk;
    std::string line;

    while (!m_ctx.shouldExit) {
        if (!readCommandLine(line))
            break;

        if (interrupt::requested()) {
            // В сценарии из файла или конвейера прерывание должно останавливать
            // работу; в интерактивном сеансе Ctrl-C лишь отменяет набранную строку.
            if (!interactive)
                return ExitInterrupted;

            interrupt::reset();
            std::cout << "\n";
            continue;
        }

        if (!isSuccess(m_router.execute(m_ctx, line)))
            exitCode = ExitFailure;
    }

    if (interrupt::requested())
        return interactive ? exitCode : ExitInterrupted;

    return exitCode;
}

bool Cli::readCommandLine(std::string &line) {
#ifdef HAVE_READLINE
    if (stdinIsTerminal()) {
        const std::string text = prompt() + " >> ";
        ReadlineBuffer input(readline(text.c_str()));
        if (!input)
            return false;

        line = input.get();
        if (!line.empty())
            add_history(line.c_str());
        return true;
    }
#endif

    // Приглашение печатается только в терминал, иначе оно засоряло бы конвейер.
    // Эта ветка работает и как запасная, когда readline недоступен.
    if (stdinIsTerminal())
        std::cout << prompt() << " >> " << std::flush;

    if (!std::getline(std::cin, line)) {
        // Прерывание сигналом не является концом ввода
        if (std::cin.eof() || !interrupt::requested())
            return false;

        std::cin.clear();
        line.clear();
        return true;
    }
    return true;
}

std::string Cli::prompt() const {
    if (!m_ctx.isConnected())
        return "ft4222";

    switch (m_ctx.device.getDeviceMode()) {
    case FTDevice::Mode::I2C_Master:
        return "ft4222[i2c]";
    case FTDevice::Mode::SPI_Master:
        return "ft4222[spi]";
    case FTDevice::Mode::GPIO:
        return "ft4222[gpio]";
    case FTDevice::Mode::Unknown:
        break;
    }
    return "ft4222";
}

void Cli::printUsage(const char *prog, std::ostream &out) {
    out << "Usage: " << prog << " [options]\n"
        << "  -h, --help           Show this help\n"
        << "  -V, --version        Show version\n"
        << "  -v, --verbose        Log backend operations to stderr\n"
        << "  -c, --command <cmd>  Run command and exit (repeatable)\n"
        << "\n"
        << "Without -c commands are read from stdin, interactively when it is a terminal.\n"
        << "Numeric arguments: addresses and data bytes are hex by default (0x is optional),\n"
        << "counts and speeds are decimal and accept 0x, 0b and 0o prefixes.\n"
        << "\nExit codes: 0 success, 1 command failed, 2 bad usage, 130 interrupted.\n"
        << "\nExamples:\n"
        << "  " << prog << " -c devices\n"
        << "  " << prog << " -c \"connect 0\" -c i2c_init -c i2c_scan\n"
        << "  printf 'connect 0\\ni2c_init\\ni2c_scan\\n' | " << prog << "\n";
}
