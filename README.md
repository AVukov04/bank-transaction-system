# Bank Transaction System

A console-based banking simulation written in C++17. The application models transfers between accounts through an approval workflow: users submit transfers, review the pending queue, approve or decline the oldest transaction, and inspect the transaction history.

The project was built as an object-oriented C++ exercise, with an emphasis on smart pointers, ownership and object lifetime, exception handling, operator overloading, and separate compilation.

> This is an educational simulation. It does not connect to real banking services, persist updated balances to disk, or provide production banking features such as authentication and authorization.

## Features

- **Accounts from a file** passed as a command-line argument.
- **Transfers between existing accounts.** New transactions are added to the pending queue and require approval.
- **FIFO approval and decline.** The oldest pending transaction is processed first. An optional transaction ID can be supplied, but it must match the oldest pending transaction.
- **Balance validation.** Transfer amounts must be finite and positive; deposits are checked for balance overflow.
- **No half-completed transfers.** Every check that can fail runs before any balance changes, so a failed transfer leaves both accounts untouched.
- **Insufficient-funds handling.** A transfer that cannot be funded is removed from the pending queue, is not added to history, and reports an error without terminating the command loop.
- **Transaction history** of up to the 10 most recently approved or declined transactions, with their original IDs and statuses.
- **Account reload.** The `reload` command reads the account file again, updates existing account objects in place, adds new accounts, and removes accounts no longer present in the file.
- **Input validation and error reporting** for invalid commands, arguments, account numbers, amounts, and transaction operations.

## Design Overview

The implementation is divided into small classes, each with its own header (`.h`) and source (`.cpp`) file.

| Component | Responsibility |
|---|---|
| `Account` | Stores an account number, owner, and balance. Validates balance changes and overloads `+=`, `-=`, and `<<`. |
| `Transaction` | Represents a transfer, stores its ID and status, and performs approval or decline operations. Overloads `<<` for transaction output. |
| `Bank` | Coordinates account loading and reloading, transaction submission, FIFO processing, and the 10-entry history. |
| `InsufficientFundsException` | Custom exception derived from `std::runtime_error`, used when an account cannot fund a transfer. |
| `main.cpp` | Handles command-line startup, parses CLI commands, and runs the interactive command loop. |

### Memory management

The project uses smart pointers rather than manually managed raw pointers:

- `std::shared_ptr<Account>` is used by the bank's account registry and by pending transactions. This allows a pending transaction to keep its original account objects alive even if those accounts are removed from the registry during reload.
- `std::unique_ptr<Transaction>` is used for the pending queue and transaction history. A transaction has one owner and is moved from the pending queue to history when processed.
- Once a transaction is approved or declined, it releases its account references. The transaction retains the account numbers, amount, ID, and status so that its history entry can still be displayed.

### Approving a transfer

`Transaction::approve()` checks whether the destination can accept the amount without overflowing before it debits the source. The debit (`operator-=`) throws `InsufficientFundsException` before it modifies the balance, and the credit (`operator+=`) cannot fail after the earlier check. A transfer is therefore either fully applied or not applied at all.

### Reload behaviour

Reloading reads and validates the file before changing the bank's account registry. If an account number already exists, its existing object is updated in place so pending transactions continue to refer to the same object. New account numbers create new objects; accounts absent from the successfully loaded file are removed from the registry. A pending transaction can therefore still complete using the account objects it originally referenced.

## Account File Format

Provide one account per line using this format:

```text
<account-number> <first-name> <last-name> <balance>
```

Example `accounts.txt`:

```text
ACC123 John Doe 2000.00
ACC456 Jane Doe 500.00
```

The first token is the account number, the last token is the balance, and the tokens between them form the owner's name. Names with more than two parts are supported. Blank lines are ignored; invalid lines are skipped with a warning. When duplicate account numbers occur, the first valid record is kept.

## Build

A C++17-compatible compiler is required. Run the commands from the directory containing the source files.

### GCC / MinGW-w64

```bash
g++ -std=c++17 -Wall -Wextra -pedantic -D_GLIBCXX_ASSERTIONS \
    main.cpp Account.cpp Transaction.cpp Bank.cpp InsufficientFundsException.cpp \
    -o bank
```

`-D_GLIBCXX_ASSERTIONS` enables additional standard-library assertions with GCC's libstdc++. It can be omitted when using a toolchain that does not support it.

### MSVC

From a Developer Command Prompt:

```bat
cl /std:c++17 /EHsc /W4 /permissive- main.cpp Account.cpp Transaction.cpp Bank.cpp InsufficientFundsException.cpp /Fe:bank.exe
```

## Run

Pass the account file path as the only command-line argument:

```bash
./bank accounts.txt
```

On Windows (Command Prompt or PowerShell):

```bat
.\bank.exe accounts.txt
```

The application exits with a non-zero status if the account file cannot be opened during startup.

## CLI Commands

| Command | Description |
|---|---|
| `submit <src> <dest> <amount>` | Submit a transfer for approval. |
| `pending` | Display pending transactions in submission order. |
| `approve [id]` | Approve the oldest pending transaction. If an ID is supplied, it must belong to that transaction. |
| `decline [id]` | Decline the oldest pending transaction. If an ID is supplied, it must belong to that transaction. |
| `history` | Display the most recent 10 processed transactions. |
| `reload` | Reload accounts from the original account file. |
| `account <number>` | Display an account's owner and current in-memory balance. |
| `help` | Display the available commands. |
| `exit` / `quit` | Exit the application. |

## Example Session

With the example `accounts.txt` shown above:

```text
> submit ACC123 ACC456 500.50
Transaction 1 submitted (Pending).
> pending
ACC123 -> ACC456: $500.50 (Pending)
> approve
Transaction 1 approved. Balances updated.
> account ACC123
Account: ACC123
Owner: John Doe
Balance: $1499.50
> history
1. [APPROVED] ACC123 -> ACC456: $500.50
> exit
```

## Tests

The [`tests/`](tests) directory is not needed to build or run the application.

- [`tests/cli_tests.py`](tests/cli_tests.py) runs the real executable through scripted sessions: 177 checks covering FIFO approval, insufficient funds, the 10-entry history, reload scenarios, file validation, and argument checking.
- [`tests/lifetime_test.cpp`](tests/lifetime_test.cpp) checks object lifetimes with `std::weak_ptr`: pending transactions are the only owners of accounts removed by a reload, and processing a transaction releases them.

Run them from the project root after building `bank` (Python 3.7 or later):

```bash
python3 tests/cli_tests.py ./bank tests/tmp

g++ -std=c++17 -I. -o lifetime_test tests/lifetime_test.cpp Account.cpp Transaction.cpp Bank.cpp InsufficientFundsException.cpp
./lifetime_test
```

On Windows, use `python`, `.\bank.exe`, and `.\lifetime_test.exe`.

## Technical Concepts Demonstrated

- Object-oriented design and separation of responsibilities
- RAII and smart-pointer ownership with `std::shared_ptr` and `std::unique_ptr`
- Move semantics when transferring transaction ownership between containers
- Standard and custom exception handling
- Operator overloading (`operator<<`, `operator+=`, and `operator-=`)
- STL containers, including `std::unordered_map` and `std::deque`
- Input validation and safe handling of object lifetimes during account reloads
- Separate compilation using header and source files
- Automated testing of the command-line interface and object lifetimes
