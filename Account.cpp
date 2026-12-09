#include "Account.h"

#include "InsufficientFundsException.h"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

Account::Account(std::string accountNumber, std::string ownerName, double initialBalance)
    : number(std::move(accountNumber)),
      owner(std::move(ownerName)),
      balance(validatedBalance(number, initialBalance)) {
}

const std::string& Account::getNumber() const {
    return number;
}

const std::string& Account::getOwner() const {
    return owner;
}

double Account::getBalance() const {
    return balance;
}

void Account::update(std::string newOwner, double newBalance) {
    balance = validatedBalance(number, newBalance);
    owner = std::move(newOwner);
}

bool Account::canDeposit(double amount) const noexcept {
    return isValidAmount(amount) && std::isfinite(balance + amount);
}

Account& Account::operator+=(double amount) {
    if (!isValidAmount(amount)) {
        throw std::invalid_argument("Amount must be a positive number.");
    }
    if (!canDeposit(amount)) {
        throw std::overflow_error("Balance overflow in account " + number + ".");
    }
    balance += amount;
    return *this;
}

Account& Account::operator-=(double amount) {
    if (!isValidAmount(amount)) {
        throw std::invalid_argument("Amount must be a positive number.");
    }
    if (amount > balance) {
        throw InsufficientFundsException(number);
    }
    balance -= amount;
    return *this;
}

bool Account::isValidAmount(double amount) noexcept {
    return std::isfinite(amount) && amount > 0.0;
}

bool Account::isValidBalance(double value) noexcept {
    return std::isfinite(value) && value >= 0.0;
}

double Account::validatedBalance(const std::string& accountNumber, double value) {
    if (!isValidBalance(value)) {
        throw std::invalid_argument("Invalid balance for account " + accountNumber + ".");
    }
    return value == 0.0 ? 0.0 : value;
}

std::string formatMoney(double amount) {
    std::ostringstream text;
    text << '$' << std::fixed << std::setprecision(2) << amount;
    return text.str();
}

std::ostream& operator<<(std::ostream& out, const Account& account) {
    return out << "Account: " << account.getNumber() << '\n'
               << "Owner: " << account.getOwner() << '\n'
               << "Balance: " << formatMoney(account.getBalance());
}
