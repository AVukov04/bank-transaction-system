#include "InsufficientFundsException.h"

InsufficientFundsException::InsufficientFundsException(const std::string& accountNumber)
    : std::runtime_error("Insufficient funds in account " + accountNumber + ".") {
}
