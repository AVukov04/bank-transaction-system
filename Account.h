#pragma once

#include <ostream>
#include <string>

class Account {
public:
    Account(std::string accountNumber, std::string ownerName, double initialBalance);

    Account(const Account&) = delete;
    Account& operator=(const Account&) = delete;

    const std::string& getNumber() const;
    const std::string& getOwner() const;
    double getBalance() const;

    void update(std::string newOwner, double newBalance);
    bool canDeposit(double amount) const noexcept;

    Account& operator+=(double amount);
    Account& operator-=(double amount);

    static bool isValidAmount(double amount) noexcept;
    static bool isValidBalance(double value) noexcept;

private:
    static double validatedBalance(const std::string& accountNumber, double value);

    std::string number;
    std::string owner;
    double balance;
};

std::string formatMoney(double amount);

std::ostream& operator<<(std::ostream& out, const Account& account);
