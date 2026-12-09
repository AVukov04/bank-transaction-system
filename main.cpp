#include "Bank.h"

#include <cstddef>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

template <typename Number>
Number parseNumber(const std::string& text, const std::string& description) {
    std::istringstream in(text);
    Number value{};
    if (!(in >> value) || !(in >> std::ws).eof()) {
        throw std::invalid_argument("Invalid " + description + " '" + text + "'.");
    }
    return value;
}

std::vector<std::string> splitWords(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> words;
    std::string word;
    while (in >> word) {
        words.push_back(word);
    }
    return words;
}

std::size_t allowedArgumentCount(const std::string& command) {
    if (command == "submit") {
        return 3;
    }
    if (command == "approve" || command == "decline" || command == "account") {
        return 1;
    }
    if (command == "pending" || command == "history" || command == "reload" || command == "help"
        || command == "exit" || command == "quit") {
        return 0;
    }
    throw std::invalid_argument("Unknown command '" + command + "'. Type 'help' for the list of commands.");
}

std::optional<int> optionalTransactionId(const std::vector<std::string>& arguments) {
    if (arguments.empty()) {
        return std::nullopt;
    }
    return parseNumber<int>(arguments.front(), "transaction id");
}

void printHelp() {
    std::cout << "Commands:\n"
              << "  submit <src> <dest> <amount>\n"
              << "  pending\n"
              << "  approve [id]\n"
              << "  decline [id]\n"
              << "  history\n"
              << "  reload\n"
              << "  account <number>\n"
              << "  help\n"
              << "  exit\n";
}

bool executeCommand(Bank& bank, const std::string& line) {
    std::vector<std::string> arguments = splitWords(line);
    if (arguments.empty()) {
        return true;
    }
    const std::string command = std::move(arguments.front());
    arguments.erase(arguments.begin());

    const std::size_t allowed = allowedArgumentCount(command);
    if (arguments.size() > allowed) {
        throw std::invalid_argument("Unexpected argument '" + arguments[allowed] + "' for command '" + command + "'.");
    }

    if (command == "submit") {
        if (arguments.size() < 3) {
            throw std::invalid_argument("Usage: submit <src> <dest> <amount>");
        }
        const int id = bank.submit(arguments[0], arguments[1], parseNumber<double>(arguments[2], "amount"));
        std::cout << "Transaction " << id << " submitted (Pending).\n";
    } else if (command == "pending") {
        bank.printPending(std::cout);
    } else if (command == "approve") {
        const int id = bank.approve(optionalTransactionId(arguments));
        std::cout << "Transaction " << id << " approved. Balances updated.\n";
    } else if (command == "decline") {
        const int id = bank.decline(optionalTransactionId(arguments));
        std::cout << "Transaction " << id << " declined.\n";
    } else if (command == "history") {
        bank.printHistory(std::cout);
    } else if (command == "reload") {
        bank.reload();
        std::cout << "Accounts reloaded.\n";
    } else if (command == "account") {
        if (arguments.empty()) {
            throw std::invalid_argument("Usage: account <number>");
        }
        std::cout << bank.getAccount(arguments.front()) << '\n';
    } else if (command == "help") {
        printHelp();
    } else if (command == "exit" || command == "quit") {
        return false;
    }
    return true;
}

void run(Bank& bank) {
    std::string line;
    bool running = true;
    while (running) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            break;
        }
        try {
            running = executeCommand(bank, line);
        } catch (const std::exception& error) {
            std::cerr << "Error: " << error.what() << '\n';
        }
    }
}

}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: bank <accounts-file>\n";
        return 1;
    }
    try {
        Bank bank(argv[1]);
        run(bank);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
