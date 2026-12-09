#include "Account.h"
#include "Bank.h"
#include "InsufficientFundsException.h"
#include "Transaction.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

using Registry = std::unordered_map<std::string, std::shared_ptr<Account>>;

template <typename Tag, typename Tag::type Member>
struct Expose {
    friend typename Tag::type memberOf(Tag) {
        return Member;
    }
};

struct BankRegistry {
    using type = Registry Bank::*;
    friend type memberOf(BankRegistry);
};

template struct Expose<BankRegistry, &Bank::accounts>;

namespace {

int failures = 0;

void expect(bool condition, const std::string& description) {
    std::cout << (condition ? "  PASS  " : "  FAIL  ") << description << '\n';
    if (!condition) {
        ++failures;
    }
}

template <typename Exception, typename Action>
std::string messageOf(Action action) {
    try {
        action();
    } catch (const Exception& error) {
        return error.what();
    } catch (const std::exception& error) {
        return std::string("<other exception: ") + error.what() + ">";
    }
    return "<no exception>";
}

void writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path, std::ios::trunc);
    file << content;
}

const Registry& registryOf(const Bank& bank) {
    return bank.*memberOf(BankRegistry{});
}

std::string historyText(const Bank& bank) {
    std::ostringstream out;
    bank.printHistory(out);
    return out.str();
}

std::string pendingText(const Bank& bank) {
    std::ostringstream out;
    bank.printPending(out);
    return out.str();
}

void testBankReleasesAccounts(const std::string& path) {
    std::cout << "== real Bank: reload with an empty file, then approve / decline / insufficient funds\n";
    writeFile(path, "ACC1 John Doe 100\nACC2 Jane Doe 50\nACC3 Poor Guy 5\n");
    Bank bank(path);

    const std::weak_ptr<Account> first = registryOf(bank).at("ACC1");
    const std::weak_ptr<Account> second = registryOf(bank).at("ACC2");
    const std::weak_ptr<Account> third = registryOf(bank).at("ACC3");
    expect(first.use_count() == 1 && second.use_count() == 1 && third.use_count() == 1,
           "after loading only the registry owns the accounts (test holds weak_ptr only)");

    bank.submit("ACC1", "ACC2", 10);
    bank.submit("ACC2", "ACC1", 20);
    bank.submit("ACC3", "ACC1", 10);
    expect(first.use_count() == 4 && second.use_count() == 3 && third.use_count() == 2,
           "each pending transaction adds exactly one owner per account");

    writeFile(path, "");
    bank.reload();
    expect(registryOf(bank).empty(), "reload with an empty file empties the registry");
    expect(first.use_count() == 3 && second.use_count() == 2 && third.use_count() == 1,
           "now the pending transactions are the only owners");

    bank.approve();
    expect(first.use_count() == 2 && second.use_count() == 1, "approve releases the transaction's two accounts");

    bank.decline();
    expect(first.use_count() == 1 && second.expired(), "decline releases them too; ACC2 is destroyed");

    expect(messageOf<InsufficientFundsException>([&] { bank.approve(); }) == "Insufficient funds in account ACC3.",
           "insufficient funds is reported with InsufficientFundsException");
    expect(first.expired() && third.expired(), "the failed transaction is destroyed; ACC1 and ACC3 are freed");

    expect(historyText(bank) == "1. [APPROVED] ACC1 -> ACC2: $10.00\n2. [DECLINED] ACC2 -> ACC1: $20.00\n",
           "history still prints although no account is alive");
    expect(pendingText(bank) == "No pending transactions.\n", "the failed transaction left the pending queue");
}

void testStatusGuard() {
    std::cout << "== Transaction: repeated approve / decline\n";
    auto source = std::make_shared<Account>("S1", "John Doe", 100);
    auto destination = std::make_shared<Account>("D1", "Jane Doe", 0);
    const std::weak_ptr<Account> watchedSource = source;
    const std::weak_ptr<Account> watchedDestination = destination;
    Transaction approved(1, std::move(source), std::move(destination), 30);

    approved.approve();
    expect(approved.getStatus() == TransactionStatus::Approved, "approve sets the status to Approved");
    expect(watchedSource.expired() && watchedDestination.expired(), "approve released both accounts");
    expect(messageOf<std::logic_error>([&] { approved.approve(); }) == "Transaction 1 has already been processed.",
           "approving twice throws std::logic_error");
    expect(messageOf<std::logic_error>([&] { approved.decline(); }) == "Transaction 1 has already been processed.",
           "declining an approved transaction throws std::logic_error");

    Transaction declined(2, std::make_shared<Account>("S2", "John Doe", 1),
                         std::make_shared<Account>("D2", "Jane Doe", 1), 1);
    declined.decline();
    expect(messageOf<std::logic_error>([&] { declined.approve(); }) == "Transaction 2 has already been processed.",
           "approving a declined transaction throws std::logic_error");
    std::ostringstream out;
    out << declined;
    expect(out.str() == "[DECLINED] S2 -> D2: $1.00", "a declined transaction prints as [DECLINED]");
}

void testOverflowIsCheckedBeforeDebit() {
    std::cout << "== Account / Transaction: overflow\n";
    const double maximum = std::numeric_limits<double>::max();
    auto payer = std::make_shared<Account>("P1", "Payer Person", maximum);
    auto receiver = std::make_shared<Account>("R1", "Receiver Person", maximum);
    Transaction transfer(1, payer, receiver, maximum);

    expect(!receiver->canDeposit(maximum), "canDeposit rejects an amount that would overflow");
    expect(messageOf<std::overflow_error>([&] { transfer.approve(); }) == "Balance overflow in account R1.",
           "approve throws std::overflow_error");
    expect(payer->getBalance() == maximum && receiver->getBalance() == maximum,
           "no half-executed transfer: both balances are unchanged");
    expect(transfer.getStatus() == TransactionStatus::Pending, "the transaction stays pending");
    expect(messageOf<std::overflow_error>([&] { *receiver += maximum; }) == "Balance overflow in account R1.",
           "operator+= rejects the same amount through canDeposit");
    expect(receiver->getBalance() == maximum, "operator+= left the balance unchanged");
}

void testNegativeZero() {
    std::cout << "== Account: -0.0 and formatting\n";
    Account account("Z1", "Zero Balance", -0.0);
    expect(!std::signbit(account.getBalance()), "the constructor stores -0.0 as +0.0");
    std::ostringstream out;
    out << account;
    expect(out.str() == "Account: Z1\nOwner: Zero Balance\nBalance: $0.00",
           "operator<< prints Account, Owner and Balance on three lines");
    account.update("Zero Balance", -0.0);
    expect(!std::signbit(account.getBalance()), "update() stores -0.0 as +0.0");

    Account emptied("E1", "Empty Account", 10);
    emptied -= 10;
    expect(emptied.getBalance() == 0.0 && !std::signbit(emptied.getBalance()),
           "withdrawing the whole balance leaves +0.0");
    expect(messageOf<std::invalid_argument>([&] { Account broken("B1", "Broken Account", -1); }) ==
               "Invalid balance for account B1.",
           "a negative balance is rejected by the constructor");
}

}

int main(int argc, char* argv[]) {
    const std::string path = argc > 1 ? argv[1] : "lifetime_accounts.txt";
    testBankReleasesAccounts(path);
    std::remove(path.c_str());
    testStatusGuard();
    testOverflowIsCheckedBeforeDebit();
    testNegativeZero();
    std::cout << (failures == 0 ? "ALL PASSED" : std::to_string(failures) + " FAILED") << '\n';
    return failures == 0 ? 0 : 1;
}
