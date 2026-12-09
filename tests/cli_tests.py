import subprocess
import sys
from pathlib import Path

if len(sys.argv) != 3:
    sys.exit("usage: python cli_tests.py <path-to-bank-executable> <scratch-directory>")

EXE = str(Path(sys.argv[1]).resolve())
WORK = Path(sys.argv[2])
WORK.mkdir(parents=True, exist_ok=True)

BASE = "ACC123 John Doe 2000\nACC456 Jane Doe 500\n"
HELP = (
    "Commands:\n"
    "  submit <src> <dest> <amount>\n"
    "  pending\n"
    "  approve [id]\n"
    "  decline [id]\n"
    "  history\n"
    "  reload\n"
    "  account <number>\n"
    "  help\n"
    "  exit\n"
)

failures = 0
checks = 0


def normalise(data):
    return data.decode("utf-8", errors="replace").replace("\r\n", "\n")


def account(number, owner, balance):
    return f"Account: {number}\nOwner: {owner}\nBalance: ${balance}\n"


def error(message):
    return f"Error: {message}\n"


def check(label, actual, expected):
    global failures, checks
    checks += 1
    if actual == expected:
        print(f"  PASS  {label}")
    else:
        failures += 1
        print(f"  FAIL  {label}")
        print(f"        expected: {expected!r}")
        print(f"        actual:   {actual!r}")


def accounts_path(slug):
    return WORK / f"{slug}.txt"


class Session:
    def __init__(self, slug, content):
        self.path = accounts_path(slug)
        self.write(content)
        self.proc = subprocess.Popen(
            [EXE, str(self.path)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        self.startup = self.read_until_prompt()

    def write(self, content):
        data = content if isinstance(content, bytes) else content.encode("utf-8")
        self.path.write_bytes(data)

    def read_until_prompt(self):
        data = bytearray()
        while True:
            chunk = self.proc.stdout.read(1)
            if not chunk:
                return normalise(bytes(data))
            data += chunk
            if data == b"> " or data.endswith(b"\n> "):
                return normalise(bytes(data[:-2]))

    def send(self, command):
        self.proc.stdin.write((command + "\n").encode("utf-8"))
        self.proc.stdin.flush()
        return self.read_until_prompt()

    def finish(self):
        self.proc.stdin.close()
        rest = normalise(self.proc.stdout.read())
        return rest, self.proc.wait()


def scenario(title, slug, content, steps, startup=""):
    print(f"\n== {title}")
    session = Session(slug, content)
    check("startup output", session.startup, startup)
    for step in steps:
        if step[0] == "cmd":
            _, command, expected = step
            check(f"> {command}", session.send(command), expected)
        elif step[0] == "write":
            session.write(step[1])
        elif step[0] == "delete":
            session.path.unlink()
    check("EOF ends the session cleanly", session.finish(), ("\n", 0))


scenario("1. normal approval + spec examples", "normal", BASE, [
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2000.00")),
    ("cmd", "submit ACC999 ACC123 100.00", error("Account ACC999 does not exist.")),
    ("cmd", "submit ACC123 ACC456 500.50", "Transaction 1 submitted (Pending).\n"),
    ("cmd", "pending", "ACC123 -> ACC456: $500.50 (Pending)\n"),
    ("cmd", "approve 5", error("Transaction 5 does not exist.")),
    ("cmd", "approve", "Transaction 1 approved. Balances updated.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "1499.50")),
    ("cmd", "account ACC456", account("ACC456", "Jane Doe", "1000.50")),
    ("cmd", "history", "1. [APPROVED] ACC123 -> ACC456: $500.50\n"),
    ("cmd", "pending", "No pending transactions.\n"),
    ("cmd", "approve", error("No pending transactions.")),
    ("cmd", "decline", error("No pending transactions.")),
    ("cmd", "help", HELP),
])

scenario("2. decline", "decline", BASE, [
    ("cmd", "submit ACC456 ACC123 100", "Transaction 1 submitted (Pending).\n"),
    ("cmd", "decline 1", "Transaction 1 declined.\n"),
    ("cmd", "account ACC456", account("ACC456", "Jane Doe", "500.00")),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2000.00")),
    ("cmd", "history", "1. [DECLINED] ACC456 -> ACC123: $100.00\n"),
    ("cmd", "decline 1", error("Transaction 1 does not exist.")),
])

scenario("3. insufficient funds: removed from pending, not in history", "insufficient", BASE, [
    ("cmd", "submit ACC123 ACC456 5000", "Transaction 1 submitted (Pending).\n"),
    ("cmd", "submit ACC456 ACC123 50", "Transaction 2 submitted (Pending).\n"),
    ("cmd", "pending", "ACC123 -> ACC456: $5000.00 (Pending)\nACC456 -> ACC123: $50.00 (Pending)\n"),
    ("cmd", "approve 2", error("Transaction 2 is not the oldest pending transaction; process transaction 1 first.")),
    ("cmd", "approve 1", error("Insufficient funds in account ACC123.")),
    ("cmd", "pending", "ACC456 -> ACC123: $50.00 (Pending)\n"),
    ("cmd", "history", "History is empty.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2000.00")),
    ("cmd", "approve 1", error("Transaction 1 does not exist.")),
    ("cmd", "approve 2", "Transaction 2 approved. Balances updated.\n"),
    ("cmd", "history", "2. [APPROVED] ACC456 -> ACC123: $50.00\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2050.00")),
])

history_steps = [("cmd", f"submit ACC123 ACC456 {i}", f"Transaction {i} submitted (Pending).\n") for i in range(1, 13)]
for i in range(1, 13):
    if i % 2:
        history_steps.append(("cmd", "approve", f"Transaction {i} approved. Balances updated.\n"))
    else:
        history_steps.append(("cmd", "decline", f"Transaction {i} declined.\n"))
history_steps.append(("cmd", "history", "".join(
    f"{i}. [{'APPROVED' if i % 2 else 'DECLINED'}] ACC123 -> ACC456: ${i}.00\n" for i in range(3, 13))))
approved_total = sum(i for i in range(1, 13) if i % 2)
history_steps.append(("cmd", "account ACC123", account("ACC123", "John Doe", f"{2000 - approved_total}.00")))
history_steps.append(("cmd", "account ACC456", account("ACC456", "Jane Doe", f"{500 + approved_total}.00")))
scenario("4. history keeps the last 10 with their real IDs", "history", BASE, history_steps)

scenario("5. reload with a lower balance: pending sees the new balance", "reload-balance", BASE, [
    ("cmd", "submit ACC123 ACC456 100", "Transaction 1 submitted (Pending).\n"),
    ("write", "ACC123 Johnny B Doe 50\nACC456 Jane Doe 500\n"),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("cmd", "account ACC123", account("ACC123", "Johnny B Doe", "50.00")),
    ("cmd", "pending", "ACC123 -> ACC456: $100.00 (Pending)\n"),
    ("cmd", "approve", error("Insufficient funds in account ACC123.")),
    ("cmd", "pending", "No pending transactions.\n"),
    ("cmd", "history", "History is empty.\n"),
])

scenario("6. reload removes an account: pending keeps the original object", "reload-remove", BASE, [
    ("cmd", "submit ACC123 ACC456 100", "Transaction 1 submitted (Pending).\n"),
    ("write", "ACC456 Jane Doe 500\n"),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("cmd", "account ACC123", error("Account ACC123 does not exist.")),
    ("cmd", "submit ACC123 ACC456 1", error("Account ACC123 does not exist.")),
    ("cmd", "pending", "ACC123 -> ACC456: $100.00 (Pending)\n"),
    ("cmd", "approve", "Transaction 1 approved. Balances updated.\n"),
    ("cmd", "account ACC456", account("ACC456", "Jane Doe", "600.00")),
    ("cmd", "history", "1. [APPROVED] ACC123 -> ACC456: $100.00\n"),
])

scenario("7. account removed and added again: old transaction uses the old object", "reload-readd", BASE, [
    ("cmd", "submit ACC123 ACC456 100", "Transaction 1 submitted (Pending).\n"),
    ("write", "ACC456 Jane Doe 500\n"),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("write", "ACC123 John Doe 10\nACC456 Jane Doe 500\n"),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "10.00")),
    ("cmd", "approve", "Transaction 1 approved. Balances updated.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "10.00")),
    ("cmd", "account ACC456", account("ACC456", "Jane Doe", "600.00")),
])

validation_file = (
    b"\xef\xbb\xbfACC1 John Doe 100\n"
    b"ACC2 Jane 50\n"
    b"ACC3 Ivan Petrov Ivanov 75.5\n"
    b"ACC1 Someone Else 999\n"
    b"ACC4 Bad Balance abc\n"
    b"ACC4 Good Balance 40\n"
    b"ACC5 Not ANumber nan\n"
    b"ACC6 Infinite Money inf\n"
    b"ACC7 Negative Money -5\n"
    b"ACC8 Trailing Chars 10abc\n"
    b"ACC9 Huge Money 1e999\n"
    b"ACC10 Negative Zero -0\n"
    b"\n"
    b"   \n"
    b"ACC11 Windows Line 12.25\r\n"
)
validation_path = accounts_path("validation")
validation_warnings = "".join(
    f"Warning: skipped line {line} of {validation_path}: {reason}\n" for line, reason in [
        (2, "expected <number> <first name> <last name> <balance>"),
        (4, "duplicate account ACC1"),
        (5, "invalid balance 'abc'"),
        (7, "invalid balance 'nan'"),
        (8, "invalid balance 'inf'"),
        (9, "invalid balance '-5'"),
        (10, "invalid balance '10abc'"),
        (11, "invalid balance '1e999'"),
    ])
scenario("8-10. file validation: duplicates, BOM, 3 names, NaN/inf/negative/trailing, -0, CRLF", "validation",
         validation_file, [
             ("cmd", "account ACC1", account("ACC1", "John Doe", "100.00")),
             ("cmd", "account ACC2", error("Account ACC2 does not exist.")),
             ("cmd", "account ACC3", account("ACC3", "Ivan Petrov Ivanov", "75.50")),
             ("cmd", "account ACC4", account("ACC4", "Good Balance", "40.00")),
             ("cmd", "account ACC5", error("Account ACC5 does not exist.")),
             ("cmd", "account ACC9", error("Account ACC9 does not exist.")),
             ("cmd", "account ACC10", account("ACC10", "Negative Zero", "0.00")),
             ("cmd", "account ACC11", account("ACC11", "Windows Line", "12.25")),
             ("cmd", "reload", validation_warnings + "Accounts reloaded.\n"),
         ], startup=validation_warnings)

scenario("9a. empty file", "empty", "", [
    ("cmd", "account ACC123", error("Account ACC123 does not exist.")),
    ("cmd", "submit ACC123 ACC456 1", error("Account ACC123 does not exist.")),
    ("cmd", "pending", "No pending transactions.\n"),
    ("cmd", "history", "History is empty.\n"),
])

scenario("9b. file with one valid line (no trailing newline)", "single", "ACC1 John Doe 10", [
    ("cmd", "account ACC1", account("ACC1", "John Doe", "10.00")),
    ("cmd", "submit ACC1 ACC1 5", error("Source and destination accounts must be different.")),
    ("cmd", "pending", "No pending transactions.\n"),
])

scenario("10. invalid command input", "invalid-input", BASE, [
    ("cmd", "submit ACC123 ACC456 nan", error("Invalid amount 'nan'.")),
    ("cmd", "submit ACC123 ACC456 inf", error("Invalid amount 'inf'.")),
    ("cmd", "submit ACC123 ACC456 -5", error("Amount must be a positive number.")),
    ("cmd", "submit ACC123 ACC456 -0", error("Amount must be a positive number.")),
    ("cmd", "submit ACC123 ACC456 0", error("Amount must be a positive number.")),
    ("cmd", "submit ACC123 ACC456 10abc", error("Invalid amount '10abc'.")),
    ("cmd", "submit ACC123 ACC456 1e999", error("Invalid amount '1e999'.")),
    ("cmd", "submit ACC123 ACC456", error("Usage: submit <src> <dest> <amount>")),
    ("cmd", "approve abc", error("Invalid transaction id 'abc'.")),
    ("cmd", "approve 1.5", error("Invalid transaction id '1.5'.")),
    ("cmd", "account", error("Usage: account <number>")),
    ("cmd", "foo", error("Unknown command 'foo'. Type 'help' for the list of commands.")),
    ("cmd", "", ""),
    ("cmd", "pending", "No pending transactions.\n"),
    ("cmd", "submit ACC123 ACC456 1", "Transaction 1 submitted (Pending).\n"),
])

missing_reload_path = accounts_path("reload-missing")
scenario("11. reload with a missing file leaves the bank unchanged", "reload-missing", BASE, [
    ("cmd", "submit ACC123 ACC456 100", "Transaction 1 submitted (Pending).\n"),
    ("cmd", "approve", "Transaction 1 approved. Balances updated.\n"),
    ("cmd", "submit ACC456 ACC123 7", "Transaction 2 submitted (Pending).\n"),
    ("delete",),
    ("cmd", "reload", error(f"Cannot open accounts file '{missing_reload_path}'.")),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "1900.00")),
    ("cmd", "account ACC456", account("ACC456", "Jane Doe", "600.00")),
    ("cmd", "pending", "ACC456 -> ACC123: $7.00 (Pending)\n"),
    ("write", BASE),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2000.00")),
    ("cmd", "approve", "Transaction 2 approved. Balances updated.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2007.00")),
])

print("\n== 11b. startup errors")
missing = WORK / "does-not-exist.txt"
result = subprocess.run([EXE, str(missing)], stdin=subprocess.DEVNULL, capture_output=True)
check("missing file at startup -> exit code 1",
      (normalise(result.stdout), normalise(result.stderr), result.returncode),
      ("", f"Error: Cannot open accounts file '{missing}'.\n", 1))
result = subprocess.run([EXE], stdin=subprocess.DEVNULL, capture_output=True)
check("no arguments -> usage, exit code 1",
      (normalise(result.stdout), normalise(result.stderr), result.returncode),
      ("", "Usage: bank <accounts-file>\n", 1))

print("\n== exit command")
session = Session("exit-command", BASE)
session.proc.stdin.write(b"exit\n")
session.proc.stdin.flush()
exit_output = normalise(session.proc.stdout.read())
check("exit stops the program with code 0", (exit_output, session.proc.wait()), ("", 0))
session.proc.stdin.close()

print("\n== quit command")
session = Session("quit-command", BASE)
session.proc.stdin.write(b"quit\n")
session.proc.stdin.flush()
quit_output = normalise(session.proc.stdout.read())
check("quit stops the program with code 0", (quit_output, session.proc.wait()), ("", 0))
session.proc.stdin.close()


def unexpected(argument, command):
    return error(f"Unexpected argument '{argument}' for command '{command}'.")


scenario("12. extra arguments are rejected before the command runs", "extra-arguments", BASE, [
    ("cmd", "pending extra", unexpected("extra", "pending")),
    ("cmd", "submit ACC123 ACC456 10 extra", unexpected("extra", "submit")),
    ("cmd", "pending", "No pending transactions.\n"),
    ("cmd", "submit ACC123 ACC456 10", "Transaction 1 submitted (Pending).\n"),
    ("cmd", "approve 1 extra", unexpected("extra", "approve")),
    ("cmd", "decline 1 extra", unexpected("extra", "decline")),
    ("cmd", "decline extra", error("Invalid transaction id 'extra'.")),
    ("cmd", "pending", "ACC123 -> ACC456: $10.00 (Pending)\n"),
    ("cmd", "account ACC123 extra", unexpected("extra", "account")),
    ("cmd", "history extra", unexpected("extra", "history")),
    ("cmd", "help extra", unexpected("extra", "help")),
    ("write", "ACC123 John Doe 999\nACC456 Jane Doe 500\n"),
    ("cmd", "reload extra", unexpected("extra", "reload")),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "2000.00")),
    ("cmd", "exit extra", unexpected("extra", "exit")),
    ("cmd", "quit extra", unexpected("extra", "quit")),
    ("cmd", "foo extra", error("Unknown command 'foo'. Type 'help' for the list of commands.")),
    ("cmd", "pending a b c", unexpected("a", "pending")),
    ("cmd", "   ", ""),
    ("cmd", "history", "History is empty.\n"),
    ("cmd", "help", HELP),
    ("cmd", "reload", "Accounts reloaded.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "999.00")),
    ("cmd", "approve 1", "Transaction 1 approved. Balances updated.\n"),
    ("cmd", "account ACC123", account("ACC123", "John Doe", "989.00")),
    ("cmd", "history", "1. [APPROVED] ACC123 -> ACC456: $10.00\n"),
])

print(f"\n{checks - failures}/{checks} checks passed")
sys.exit(1 if failures else 0)
