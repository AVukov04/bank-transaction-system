#include "Transaction.h"

#include "Account.h"

#include <stdexcept>
#include <utility>

Transaction::Transaction(int transactionId,
                         std::shared_ptr<Account> from,
                         std::shared_ptr<Account> to,
                         double transferAmount)
    : id(transactionId),
      source(std::move(from)),
      destination(std::move(to)),
      amount(transferAmount),
      status(TransactionStatus::Pending) {
    if (!source || !destination) {
        throw std::invalid_argument("A transaction needs a source and a destination account.");
    }
    if (source == destination) {
        throw std::invalid_argument("Source and destination accounts must be different.");
    }
    if (!Account::isValidAmount(amount)) {
        throw std::invalid_argument("Amount must be a positive number.");
    }
    sourceNumber = source->getNumber();
    destinationNumber = destination->getNumber();
}

int Transaction::getId() const {
    return id;
}

TransactionStatus Transaction::getStatus() const {
    return status;
}

void Transaction::approve() {
    requirePending();
    if (!destination->canDeposit(amount)) {
        throw std::overflow_error("Balance overflow in account " + destinationNumber + ".");
    }
    *source -= amount;
    *destination += amount;
    status = TransactionStatus::Approved;
    releaseAccounts();
}

void Transaction::decline() {
    requirePending();
    status = TransactionStatus::Declined;
    releaseAccounts();
}

void Transaction::requirePending() const {
    if (status != TransactionStatus::Pending) {
        throw std::logic_error("Transaction " + std::to_string(id) + " has already been processed.");
    }
}

void Transaction::releaseAccounts() noexcept {
    source.reset();
    destination.reset();
}

std::ostream& operator<<(std::ostream& out, const Transaction& transaction) {
    const std::string transfer = transaction.sourceNumber + " -> " + transaction.destinationNumber
                                 + ": " + formatMoney(transaction.amount);
    switch (transaction.status) {
        case TransactionStatus::Pending:
            return out << transfer << " (Pending)";
        case TransactionStatus::Approved:
            return out << "[APPROVED] " << transfer;
        case TransactionStatus::Declined:
            return out << "[DECLINED] " << transfer;
    }
    return out;
}
