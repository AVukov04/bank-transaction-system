#pragma once

#include "Account.h"
#include "Transaction.h"

#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <utility>

class Bank {
public:
    explicit Bank(std::string accountsFilePath);

    Bank(const Bank&) = delete;
    Bank& operator=(const Bank&) = delete;

    void reload();

    int submit(const std::string& sourceNumber, const std::string& destinationNumber, double amount);
    int approve(std::optional<int> transactionId = std::nullopt);
    int decline(std::optional<int> transactionId = std::nullopt);

    const Account& getAccount(const std::string& number) const;
    void printPending(std::ostream& out) const;
    void printHistory(std::ostream& out) const;

private:
    using AccountRecords = std::unordered_map<std::string, std::pair<std::string, double>>;

    AccountRecords readAccountsFile() const;
    const std::shared_ptr<Account>& findAccount(const std::string& number) const;
    Transaction& oldestPending(std::optional<int> transactionId);
    void moveOldestToHistory();

    static constexpr std::size_t historyLimit = 10;

    std::string accountsFile;
    std::unordered_map<std::string, std::shared_ptr<Account>> accounts;
    std::deque<std::unique_ptr<Transaction>> pending;
    std::deque<std::unique_ptr<Transaction>> history;
    int nextTransactionId = 1;
};
