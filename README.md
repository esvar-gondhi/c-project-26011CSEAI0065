# Bank Account & Transaction Ledger

A menu-driven C11 console application for managing bank accounts and recording a full transaction ledger. Built using a **nested `Date` structure inside the `Account` structure**, with strict input validation and minimum-balance enforcement across withdrawals and transfers.

**File:** `c-project-26011CSEAI0065.c`  
**Roll No:** `26011CSEAI0065`

---

## Features

- **Open New Accounts** — Auto-assigns sequential account numbers starting at `1001`, supports `Savings`, `Current`, and `Salary` accounts, validates opening balances against account minimums, validates dates (including Gregorian leap years), and records an `OPENING` ledger entry.
- **Deposit Funds** — Validates account existence, positive monetary amounts (up to 2 decimal places), and dates; updates balance and `lastTxnDate` (only when the transaction date is newer or equal).
- **Withdraw Funds** — Enforces per-account-type minimum balance rules and displays current balance, required minimum, and maximum withdrawable amount when a withdrawal is rejected.
- **Transfer Funds Between Accounts** — Validates both accounts exist and differ, enforces the source account's minimum balance, updates both accounts atomically, and logs paired `TRANSFER OUT` and `TRANSFER IN` entries with counterparty IDs.
- **List Accounts Below Threshold** — Displays all accounts whose balance is strictly below a user-specified threshold in a formatted table.
- **View All Accounts** — Lists every account with holder name, type, balance, minimum balance, last transaction date, and combined total balance.
- **View Account Details & History** — Shows an account's summary (including available withdrawable balance) along with its individual transaction history.
- **View Full Transaction Ledger** — Displays every recorded transaction chronologically with transaction ID, date, account number, type, counterparty account, amount, post-transaction balance, and note.
- **Safe Input Handling** — Line-buffered parsing (`fgets` + `strtol`/`strtod`) rejects malformed numbers, negative or zero amounts, extra decimal places, oversized input lines, and invalid dates, and exits cleanly on EOF.

---

## Account Types & Minimum Balances

| Account Type | Minimum Balance |
| :--- | ---: |
| `Savings` | Rs. 1000.00 |
| `Current` | Rs. 5000.00 |
| `Salary` | Rs. 0.00 |

---

## Data Structures

`struct Date` is defined directly inside `struct Account` and reused by `struct Transaction` and the date helper functions:

```c
typedef struct Account {
    int accountNumber;
    char holderName[MAX_NAME_LEN];
    char accountType[MAX_TYPE_LEN];
    double balance;
    struct Date {
        int day;
        int month;
        int year;
    } lastTxnDate;
} Account;

typedef struct Transaction {
    int txnId;
    int accountNumber;
    int counterpartyAccount; /* 0 when not a transfer */
    char type[MAX_TXN_TYPE_LEN];
    double amount;
    double balanceAfter;
    struct Date date;
    char note[MAX_NOTE_LEN];
} Transaction;
```

Limits configured via macros in `c-project-26011CSEAI0065.c`:
- `MAX_ACCOUNTS`: `100`
- `MAX_TRANSACTIONS`: `1000`
- Supported date years: `1900`–`2100`

---

## Project Structure

```text
c-project-26011CSEAI0065/
├── c-project-26011CSEAI0065.c   # Main source code (ISO C11)
├── README.md                    # Project documentation
└── .gitignore                   # Ignores compiled binaries and temp files
```

---

## Build & Run

Requires any ISO C11-compatible compiler such as GCC (no external libraries or `-lm` needed).

### Compile

**Windows (MinGW / MSYS2 GCC):**
```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -o c-project-26011CSEAI0065.exe c-project-26011CSEAI0065.c
```

**Linux / macOS:**
```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -o c-project-26011CSEAI0065 c-project-26011CSEAI0065.c
```

### Run

**Windows:**
```powershell
.\c-project-26011CSEAI0065.exe
```

**Linux / macOS:**
```bash
./c-project-26011CSEAI0065
```

---

## Menu Overview

```text
==================================================
       BANK ACCOUNT & TRANSACTION LEDGER
==================================================
  1. Open New Account
  2. Deposit Funds
  3. Withdraw Funds
  4. Transfer Funds Between Accounts
  5. List Accounts Below Threshold
  6. View All Accounts
  7. View Account Details & History
  8. View Full Transaction Ledger
  0. Exit
--------------------------------------------------
```

---

## Sample Output

### All Bank Accounts
```text
+--------+----------------------+---------+------------------+------------------+--------------+
| Acc No | Holder Name          | Type    |     Balance (Rs) |     Min Bal (Rs) | Last Txn     |
+--------+----------------------+---------+------------------+------------------+--------------+
| 1001   | Aarav Sharma         | Savings |          4000.00 |          1000.00 | 20/03/2026   |
| 1002   | Priya Nair           | Current |          5000.00 |          5000.00 | 20/03/2026   |
| 1003   | Rohan Verma          | Salary  |             0.00 |             0.00 | 10/03/2026   |
+--------+----------------------+---------+------------------+------------------+--------------+
  Total Accounts: 3 | Combined Balance: Rs. 9000.00
```

### Minimum-Balance Rejection
```text
  [Rejected] Withdrawal violates minimum balance rule.
    Current Balance : Rs. 1500.50
    Requested Amount: Rs. 500.51
    Minimum Required: Rs. 1000.00 (Savings)
    Max Withdrawable: Rs. 500.50
```

### Complete Transaction Ledger
```text
+-------+------------+--------+--------------+------+----------------+----------------+----------------------+
| TxnID | Date       | Acc No | Type         | Peer |    Amount (Rs) |   Balance (Rs) | Note                 |
+-------+------------+--------+--------------+------+----------------+----------------+----------------------+
| 1     | 29/02/2024 | 1001   | OPENING      | -    |        1000.50 |        1000.50 | Account opened       |
| 2     | 05/03/2026 | 1002   | OPENING      | -    |        6000.00 |        6000.00 | Account opened       |
| 3     | 10/03/2026 | 1003   | OPENING      | -    |           0.00 |           0.00 | Account opened       |
| 4     | 15/03/2026 | 1001   | DEPOSIT      | -    |         500.00 |        1500.50 | Cash deposit         |
| 5     | 16/03/2026 | 1001   | WITHDRAW     | -    |         500.50 |        1000.00 | Cash withdrawal      |
| 6     | 12/03/2026 | 1001   | DEPOSIT      | -    |        2000.00 |        3000.00 | Cash deposit         |
| 7     | 20/03/2026 | 1002   | TRANSFER OUT | 1001 |        1000.00 |        5000.00 | To Acc 1001          |
| 8     | 20/03/2026 | 1001   | TRANSFER IN  | 1002 |        1000.00 |        4000.00 | From Acc 1002        |
+-------+------------+--------+--------------+------+----------------+----------------+----------------------+
  Total Transactions: 8
```

---

## Author

- **Roll No:** `26011CSEAI0065`
