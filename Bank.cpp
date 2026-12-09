#include "Bank.h"

#include "InsufficientFundsException.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

const std::string utf8ByteOrderMark = "\xEF\xBB\xBF";

std::optional<double> parseBalance(const std::string& text) {
    std::istringstream in(text);
    double value = 0.0;
    if (!(in >> value) || !(in >> std::ws).eof() || !Account::isValidBalance(value)) {
        return std::nullopt;
    }
    return value;
}

void warnSkippedLine(const std::string& file, std::size_t lineNumber, const std::string& reason) {
    std::cerr << "Warning: skipped line " << lineNumber << " of " << file << ": " << reason << '\n';
}

}

Bank::Bank(std::string accountsFilePath)
    : accountsFile(std::move(accountsFilePath)) {
    reload();
}

void Bank::reload() {
    AccountRecords records = readAccountsFile();

    std::unordered_map<std::string, std::shared_ptr<Account>> refreshed;
    for (auto& [number, record] : records) {
        auto& [owner, balance] = record;
        const auto existing = accounts.find(number);
        if (existing != accounts.end()) {
            existing->second->update(std::move(owner), balance);
            refreshed.emplace(number, existing->second);
        } else {
            refreshed.emplace(number, std::make_shared<Account>(number, std::move(owner), balance));
        }
    }
    accounts = std::move(refreshed);
}

int Bank::submit(const std::string& sourceNumber, const std::string& destinationNumber, double amount) {
    const std::shared_ptr<Account>& source = findAccount(sourceNumber);
    const std::shared_ptr<Account>& destination = findAccount(destinationNumber);
    pending.push_back(std::make_unique<Transaction>(nextTransactionId, source, destination, amount));
    return nextTransactionId++;
}

int Bank::approve(std::optional<int> transactionId) {
    Transaction& transaction = oldestPending(transactionId);
    try {
        transaction.approve();
    } catch (const InsufficientFundsException&) {
        pending.pop_front();
        throw;
    }
    const int approvedId = transaction.getId();
    moveOldestToHistory();
    return approvedId;
}

int Bank::decline(std::optional<int> transactionId) {
    Transaction& transaction = oldestPending(transactionId);
    transaction.decline();
    const int declinedId = transaction.getId();
    moveOldestToHistory();
    return declinedId;
}

const Account& Bank::getAccount(const std::string& number) const {
    return *findAccount(number);
}

void Bank::printPending(std::ostream& out) const {
    if (pending.empty()) {
        out << "No pending transactions.\n";
        return;
    }
    for (const auto& transaction : pending) {
        out << *transaction << '\n';
    }
}

void Bank::printHistory(std::ostream& out) const {
    if (history.empty()) {
        out << "History is empty.\n";
        return;
    }
    for (const auto& transaction : history) {
        out << transaction->getId() << ". " << *transaction << '\n';
    }
}

Bank::AccountRecords Bank::readAccountsFile() const {
    std::ifstream file(accountsFile);
    if (!file) {
        throw std::runtime_error("Cannot open accounts file '" + accountsFile + "'.");
    }

    AccountRecords records;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(file, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.rfind(utf8ByteOrderMark, 0) == 0) {
            line.erase(0, utf8ByteOrderMark.size());
        }

        std::istringstream in(line);
        std::vector<std::string> tokens;
        std::string token;
        while (in >> token) {
            tokens.push_back(token);
        }

        if (tokens.empty()) {
            continue;
        }
        if (tokens.size() < 4) {
            warnSkippedLine(accountsFile, lineNumber, "expected <number> <first name> <last name> <balance>");
            continue;
        }

        const std::optional<double> balance = parseBalance(tokens.back());
        if (!balance) {
            warnSkippedLine(accountsFile, lineNumber, "invalid balance '" + tokens.back() + "'");
            continue;
        }

        std::string owner = tokens[1];
        for (std::size_t i = 2; i + 1 < tokens.size(); ++i) {
            owner += ' ' + tokens[i];
        }

        if (!records.emplace(tokens.front(), std::make_pair(std::move(owner), *balance)).second) {
            warnSkippedLine(accountsFile, lineNumber, "duplicate account " + tokens.front());
        }
    }

    if (file.bad()) {
        throw std::runtime_error("Cannot read accounts file '" + accountsFile + "'.");
    }
    return records;
}

const std::shared_ptr<Account>& Bank::findAccount(const std::string& number) const {
    const auto found = accounts.find(number);
    if (found == accounts.end()) {
        throw std::invalid_argument("Account " + number + " does not exist.");
    }
    return found->second;
}

Transaction& Bank::oldestPending(std::optional<int> transactionId) {
    if (transactionId) {
        const auto match = std::find_if(pending.begin(), pending.end(),
                                        [&](const std::unique_ptr<Transaction>& transaction) {
                                            return transaction->getId() == *transactionId;
                                        });
        if (match == pending.end()) {
            throw std::out_of_range("Transaction " + std::to_string(*transactionId) + " does not exist.");
        }
        if (match != pending.begin()) {
            throw std::invalid_argument("Transaction " + std::to_string(*transactionId)
                                        + " is not the oldest pending transaction; process transaction "
                                        + std::to_string(pending.front()->getId()) + " first.");
        }
    }
    if (pending.empty()) {
        throw std::out_of_range("No pending transactions.");
    }
    return *pending.front();
}

void Bank::moveOldestToHistory() {
    history.push_back(std::move(pending.front()));
    pending.pop_front();
    if (history.size() > historyLimit) {
        history.pop_front();
    }
}
