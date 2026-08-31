#include "CommandRouter.hpp"

#include <iostream>
#include <stdexcept>

void CommandRouter::registerCommand(const std::string &name, CommandFn fn,
                                    const std::string &desc) {
    if (m_commands.count(name))
        throw std::logic_error("Command already registered: " + name);

    m_commands.emplace(name, CommandEntry{std::move(fn), desc});
}

ExecStatus CommandRouter::execute(AppContext &ctx, const std::string &line) const {
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    if (cmd.empty())
        return ExecStatus::Empty;

    const auto it = m_commands.find(cmd);
    if (it == m_commands.end()) {
        std::cerr << "Unknown command: " << cmd << " (type 'help' for the command list)\n";
        return ExecStatus::UnknownCommand;
    }

    try {
        return it->second.fn(ctx, iss) ? ExecStatus::Ok : ExecStatus::Failed;
    } catch (const std::exception &ex) {
        std::cerr << cmd << ": " << ex.what() << "\n";
        return ExecStatus::Failed;
    } catch (...) {
        std::cerr << cmd << ": unknown error\n";
        return ExecStatus::Failed;
    }
}

std::vector<std::pair<std::string, std::string>> CommandRouter::listCommands() const {
    std::vector<std::pair<std::string, std::string>> res;
    res.reserve(m_commands.size());
    for (const auto &p : m_commands)
        res.emplace_back(p.first, p.second.desc);
    return res;
}

std::vector<std::string> CommandRouter::completions(const std::string &prefix) const {
    std::vector<std::string> res;
    for (auto it = m_commands.lower_bound(prefix); it != m_commands.end(); ++it) {
        if (it->first.compare(0, prefix.size(), prefix) != 0)
            break;
        res.push_back(it->first);
    }
    return res;
}

const std::string *CommandRouter::findDescription(const std::string &name) const {
    const auto it = m_commands.find(name);
    if (it == m_commands.end())
        return nullptr;
    return &it->second.desc;
}
