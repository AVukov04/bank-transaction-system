#pragma once

#include <memory>
#include <ostream>
#include <string>

class Account;

enum class TransactionStatus {
    Pending,
    Approved,
    Declined
};

class Transaction {
public:
    Transaction(int transactionId,
                std::shared_ptr<Account> from,
                std::shared_ptr<Account> to,
                double transferAmount);

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    int getId() const;
    TransactionStatus getStatus() const;

    void approve();
    void decline();

    friend std::ostream& operator<<(std::ostream& out, const Transaction& transaction);

private:
    void requirePending() const;
    void releaseAccounts() noexcept;

    int id;
    std::shared_ptr<Account> source;
    std::shared_ptr<Account> destination;
    std::string sourceNumber;
    std::string destinationNumber;
    double amount;
    TransactionStatus status;
};
