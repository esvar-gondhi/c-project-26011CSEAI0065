/*
 * Project : Bank Account & Transaction Ledger
 * File    : c-project-26011CSEAI0065.c
 * Author  : Roll No. 26011CSEAI0065
 * Standard: ISO C11
 *
 * Description:
 *   Menu-driven bank account management and transaction ledger system in C.
 *   Uses a nested Date structure inside the Account structure and supports:
 *     - Opening accounts (Savings, Current, Salary) with minimum-balance checks
 *     - Depositing funds
 *     - Withdrawing funds (strictly enforcing minimum balance)
 *     - Transferring funds between accounts (atomic update + dual ledger entries)
 *     - Listing accounts below a specified balance threshold
 *     - Viewing all accounts, searching account details/history, and viewing
 *       the complete transaction ledger
 */

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ACCOUNTS 100
#define MAX_TRANSACTIONS 1000
#define MAX_NAME_LEN 64
#define MAX_TYPE_LEN 16
#define MAX_TXN_TYPE_LEN 16
#define MAX_NOTE_LEN 64
#define INPUT_BUF_SIZE 256

#define STARTING_ACCOUNT_NO 1001
#define MIN_YEAR 1900
#define MAX_YEAR 2100

#define MIN_BAL_SAVINGS 1000.00
#define MIN_BAL_CURRENT 5000.00
#define MIN_BAL_SALARY 0.00

#define EPS 1e-6

/* Account structure with nested Date structure */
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

/* Transaction ledger entry reusing the nested Date structure */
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

/* Ledger container holding all accounts and transaction history */
typedef struct BankLedger {
    Account accounts[MAX_ACCOUNTS];
    int accountCount;
    int nextAccountNumber;
    Transaction transactions[MAX_TRANSACTIONS];
    int transactionCount;
    int nextTxnId;
} BankLedger;

/* ---------- Utility & Input Helpers ---------- */

static void trimWhitespace(char *str) {
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }

    size_t start = 0;
    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, len - start + 1);
    }
}

/* Returns 1 on success, 0 on EOF, -1 if input exceeded buffer and was flushed */
static int readRawLine(const char *prompt, char *buf, size_t size) {
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else if (!feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* Discard remaining characters on oversized line */
        }
        return -1;
    }

    trimWhitespace(buf);
    return 1;
}

static int readNonEmptyText(const char *prompt, char *out, size_t outSize) {
    char buf[INPUT_BUF_SIZE];
    for (;;) {
        int status = readRawLine(prompt, buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status == -1 || strlen(buf) >= outSize) {
            printf("  [Error] Input is too long (max %zu characters). Try again.\n",
                   outSize - 1);
            continue;
        }
        if (buf[0] == '\0') {
            printf("  [Error] Input cannot be empty. Try again.\n");
            continue;
        }
        strcpy(out, buf);
        return 1;
    }
}

static int readInt(const char *prompt, int *out) {
    char buf[INPUT_BUF_SIZE];
    for (;;) {
        int status = readRawLine(prompt, buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status == -1 || buf[0] == '\0') {
            printf("  [Error] Please enter a valid integer.\n");
            continue;
        }

        errno = 0;
        char *end = NULL;
        long val = strtol(buf, &end, 10);
        if (errno == ERANGE || end == buf || *end != '\0' ||
            val < INT_MIN || val > INT_MAX) {
            printf("  [Error] Invalid integer '%s'. Try again.\n", buf);
            continue;
        }

        *out = (int)val;
        return 1;
    }
}

static int isFiniteDouble(double v) {
    /* True iff v is neither NaN nor Infinity (no <math.h> required) */
    return (v == v) && ((v - v) == 0.0);
}

static int hasValidCents(double v) {
    double scaled = v * 100.0;
    long long rounded = (long long)(scaled + (scaled >= 0.0 ? 0.5 : -0.5));
    double diff = scaled - (double)rounded;
    if (diff < 0.0) {
        diff = -diff;
    }
    return diff < 1e-4;
}

static double normalizeMoney(double v) {
    double scaled = v * 100.0;
    long long rounded = (long long)(scaled + (scaled >= 0.0 ? 0.5 : -0.5));
    double result = (double)rounded / 100.0;
    if (result > -EPS && result < EPS) {
        return 0.0;
    }
    return result;
}

static int readAmount(const char *prompt, double *out, int allowZero) {
    char buf[INPUT_BUF_SIZE];
    for (;;) {
        int status = readRawLine(prompt, buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status == -1 || buf[0] == '\0') {
            printf("  [Error] Please enter a valid amount.\n");
            continue;
        }

        errno = 0;
        char *end = NULL;
        double val = strtod(buf, &end);
        if (errno == ERANGE || end == buf || *end != '\0' || !isFiniteDouble(val)) {
            printf("  [Error] Invalid amount '%s'. Enter a number like 1500.50.\n", buf);
            continue;
        }
        if (allowZero) {
            if (val < 0.0) {
                printf("  [Error] Amount cannot be negative.\n");
                continue;
            }
        } else {
            if (val <= 0.0) {
                printf("  [Error] Amount must be greater than zero.\n");
                continue;
            }
        }
        if (val > 1e12) {
            printf("  [Error] Amount exceeds supported limit (Rs. 1,000,000,000,000.00).\n");
            continue;
        }
        if (!hasValidCents(val)) {
            printf("  [Error] Please enter at most 2 decimal places.\n");
            continue;
        }

        *out = normalizeMoney(val);
        return 1;
    }
}

/* ---------- Date Helpers ---------- */

static int isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int daysInMonth(int month, int year) {
    static const int days[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return days[month - 1];
}

static int isValidDate(struct Date d) {
    if (d.year < MIN_YEAR || d.year > MAX_YEAR) {
        return 0;
    }
    if (d.month < 1 || d.month > 12) {
        return 0;
    }
    int maxDay = daysInMonth(d.month, d.year);
    return d.day >= 1 && d.day <= maxDay;
}

static int compareDates(struct Date a, struct Date b) {
    if (a.year != b.year) {
        return (a.year < b.year) ? -1 : 1;
    }
    if (a.month != b.month) {
        return (a.month < b.month) ? -1 : 1;
    }
    if (a.day != b.day) {
        return (a.day < b.day) ? -1 : 1;
    }
    return 0;
}

static void formatDate(struct Date d, char *out, size_t outSize) {
    snprintf(out, outSize, "%02d/%02d/%04d", d.day, d.month, d.year);
}

static int readDate(const char *prompt, struct Date *out) {
    char buf[INPUT_BUF_SIZE];
    for (;;) {
        int status = readRawLine(prompt, buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status == -1 || buf[0] == '\0') {
            printf("  [Error] Enter a valid date as DD/MM/YYYY (e.g., 23/12/2026).\n");
            continue;
        }

        int d = 0, m = 0, y = 0;
        char sep1 = '\0', sep2 = '\0', extra = '\0';
        int parsed = sscanf(buf, "%d%c%d%c%d %c", &d, &sep1, &m, &sep2, &y, &extra);
        int validSeps = (sep1 == '/' || sep1 == '-' || sep1 == ' ') &&
                        (sep2 == '/' || sep2 == '-' || sep2 == ' ');

        struct Date candidate;
        candidate.day = d;
        candidate.month = m;
        candidate.year = y;

        if (parsed != 5 || !validSeps || !isValidDate(candidate)) {
            printf("  [Error] Invalid date '%s'. Use DD/MM/YYYY (%d-%d).\n",
                   buf, MIN_YEAR, MAX_YEAR);
            continue;
        }

        *out = candidate;
        return 1;
    }
}

/* ---------- Ledger Core Helpers ---------- */

static void initLedger(BankLedger *ledger) {
    memset(ledger, 0, sizeof(*ledger));
    ledger->nextAccountNumber = STARTING_ACCOUNT_NO;
    ledger->nextTxnId = 1;
}

static double getMinimumBalance(const char *accountType) {
    if (strcmp(accountType, "Savings") == 0) {
        return MIN_BAL_SAVINGS;
    }
    if (strcmp(accountType, "Current") == 0) {
        return MIN_BAL_CURRENT;
    }
    return MIN_BAL_SALARY;
}

static int findAccountIndex(const BankLedger *ledger, int accountNumber) {
    for (int i = 0; i < ledger->accountCount; i++) {
        if (ledger->accounts[i].accountNumber == accountNumber) {
            return i;
        }
    }
    return -1;
}

static int recordTransaction(BankLedger *ledger,
                             int accountNumber,
                             int counterpartyAccount,
                             const char *type,
                             double amount,
                             double balanceAfter,
                             struct Date date,
                             const char *note) {
    if (ledger->transactionCount >= MAX_TRANSACTIONS) {
        printf("  [Warning] Transaction ledger is full (%d entries); entry not logged.\n",
               MAX_TRANSACTIONS);
        return 0;
    }

    Transaction *txn = &ledger->transactions[ledger->transactionCount++];
    txn->txnId = ledger->nextTxnId++;
    txn->accountNumber = accountNumber;
    txn->counterpartyAccount = counterpartyAccount;
    snprintf(txn->type, sizeof(txn->type), "%s", type);
    txn->amount = normalizeMoney(amount);
    txn->balanceAfter = normalizeMoney(balanceAfter);
    txn->date = date;
    snprintf(txn->note, sizeof(txn->note), "%s", (note != NULL) ? note : "-");
    return 1;
}

static void printAccountHeader(void) {
    printf("+--------+----------------------+---------+------------------+------------------+--------------+\n");
    printf("| Acc No | Holder Name          | Type    |     Balance (Rs) |     Min Bal (Rs) | Last Txn     |\n");
    printf("+--------+----------------------+---------+------------------+------------------+--------------+\n");
}

static void printAccountRow(const Account *acc) {
    char dateStr[16];
    formatDate(acc->lastTxnDate, dateStr, sizeof(dateStr));
    printf("| %-6d | %-20.20s | %-7s | %16.2f | %16.2f | %-12s |\n",
           acc->accountNumber,
           acc->holderName,
           acc->accountType,
           acc->balance,
           getMinimumBalance(acc->accountType),
           dateStr);
}

static void printAccountFooter(void) {
    printf("+--------+----------------------+---------+------------------+------------------+--------------+\n");
}

static void printLedgerHeader(void) {
    printf("+-------+------------+--------+--------------+------+----------------+----------------+----------------------+\n");
    printf("| TxnID | Date       | Acc No | Type         | Peer |    Amount (Rs) |   Balance (Rs) | Note                 |\n");
    printf("+-------+------------+--------+--------------+------+----------------+----------------+----------------------+\n");
}

static void printLedgerRow(const Transaction *txn) {
    char dateStr[16];
    char peerStr[12];
    formatDate(txn->date, dateStr, sizeof(dateStr));
    if (txn->counterpartyAccount > 0) {
        snprintf(peerStr, sizeof(peerStr), "%d", txn->counterpartyAccount);
    } else {
        snprintf(peerStr, sizeof(peerStr), "-");
    }

    printf("| %-5d | %-10s | %-6d | %-12s | %-4s | %14.2f | %14.2f | %-20.20s |\n",
           txn->txnId,
           dateStr,
           txn->accountNumber,
           txn->type,
           peerStr,
           txn->amount,
           txn->balanceAfter,
           txn->note);
}

static void printLedgerFooter(void) {
    printf("+-------+------------+--------+--------------+------+----------------+----------------+----------------------+\n");
}

static int selectAccountType(char *typeOut, size_t outSize, double *minBalOut) {
    for (;;) {
        printf("\n  Select Account Type:\n");
        printf("    1. Savings (Min balance: Rs. %.2f)\n", MIN_BAL_SAVINGS);
        printf("    2. Current (Min balance: Rs. %.2f)\n", MIN_BAL_CURRENT);
        printf("    3. Salary  (Min balance: Rs. %.2f)\n", MIN_BAL_SALARY);

        int choice = 0;
        if (!readInt("  Choice (1-3): ", &choice)) {
            return 0;
        }
        switch (choice) {
            case 1:
                snprintf(typeOut, outSize, "Savings");
                *minBalOut = MIN_BAL_SAVINGS;
                return 1;
            case 2:
                snprintf(typeOut, outSize, "Current");
                *minBalOut = MIN_BAL_CURRENT;
                return 1;
            case 3:
                snprintf(typeOut, outSize, "Salary");
                *minBalOut = MIN_BAL_SALARY;
                return 1;
            default:
                printf("  [Error] Please choose 1, 2, or 3.\n");
                break;
        }
    }
}

/* ---------- Core Banking Operations ---------- */

static int openAccount(BankLedger *ledger) {
    printf("\n--- Open New Account ---\n");
    if (ledger->accountCount >= MAX_ACCOUNTS) {
        printf("  [Error] Maximum account limit (%d) reached.\n", MAX_ACCOUNTS);
        return 1;
    }

    char holderName[MAX_NAME_LEN];
    if (!readNonEmptyText("  Holder Name: ", holderName, sizeof(holderName))) {
        return 0;
    }

    char accountType[MAX_TYPE_LEN];
    double minBalance = 0.0;
    if (!selectAccountType(accountType, sizeof(accountType), &minBalance)) {
        return 0;
    }

    double initialBalance = 0.0;
    for (;;) {
        char prompt[96];
        snprintf(prompt, sizeof(prompt),
                 "  Opening Deposit (Rs., min %.2f): ", minBalance);
        if (!readAmount(prompt, &initialBalance, (minBalance == 0.0))) {
            return 0;
        }
        if (initialBalance + EPS < minBalance) {
            printf("  [Error] %s account requires at least Rs. %.2f to open.\n",
                   accountType, minBalance);
            continue;
        }
        break;
    }

    struct Date openDate;
    if (!readDate("  Opening Date (DD/MM/YYYY): ", &openDate)) {
        return 0;
    }

    Account *acc = &ledger->accounts[ledger->accountCount++];
    acc->accountNumber = ledger->nextAccountNumber++;
    strcpy(acc->holderName, holderName);
    strcpy(acc->accountType, accountType);
    acc->balance = normalizeMoney(initialBalance);
    acc->lastTxnDate = openDate;

    recordTransaction(ledger,
                      acc->accountNumber,
                      0,
                      "OPENING",
                      acc->balance,
                      acc->balance,
                      openDate,
                      "Account opened");

    char dateStr[16];
    formatDate(openDate, dateStr, sizeof(dateStr));
    printf("\n  [Success] Account opened!\n");
    printf("    Account Number : %d\n", acc->accountNumber);
    printf("    Holder Name    : %s\n", acc->holderName);
    printf("    Account Type   : %s (Min Balance: Rs. %.2f)\n",
           acc->accountType, minBalance);
    printf("    Opening Balance: Rs. %.2f\n", acc->balance);
    printf("    Opening Date   : %s\n", dateStr);
    return 1;
}

static int depositFunds(BankLedger *ledger) {
    printf("\n--- Deposit Funds ---\n");
    if (ledger->accountCount == 0) {
        printf("  [Info] No accounts exist yet. Open an account first.\n");
        return 1;
    }

    int accNo = 0;
    if (!readInt("  Account Number: ", &accNo)) {
        return 0;
    }
    int idx = findAccountIndex(ledger, accNo);
    if (idx < 0) {
        printf("  [Error] Account %d not found.\n", accNo);
        return 1;
    }

    double amount = 0.0;
    if (!readAmount("  Deposit Amount (Rs.): ", &amount, 0)) {
        return 0;
    }

    struct Date txnDate;
    if (!readDate("  Transaction Date (DD/MM/YYYY): ", &txnDate)) {
        return 0;
    }

    Account *acc = &ledger->accounts[idx];
    acc->balance = normalizeMoney(acc->balance + amount);
    if (compareDates(txnDate, acc->lastTxnDate) >= 0) {
        acc->lastTxnDate = txnDate;
    }

    recordTransaction(ledger,
                      acc->accountNumber,
                      0,
                      "DEPOSIT",
                      amount,
                      acc->balance,
                      txnDate,
                      "Cash deposit");

    char dateStr[16];
    formatDate(acc->lastTxnDate, dateStr, sizeof(dateStr));
    printf("\n  [Success] Deposited Rs. %.2f into Account %d (%s).\n",
           amount, acc->accountNumber, acc->holderName);
    printf("    Updated Balance: Rs. %.2f | Last Txn Date: %s\n",
           acc->balance, dateStr);
    return 1;
}

static int withdrawFunds(BankLedger *ledger) {
    printf("\n--- Withdraw Funds ---\n");
    if (ledger->accountCount == 0) {
        printf("  [Info] No accounts exist yet. Open an account first.\n");
        return 1;
    }

    int accNo = 0;
    if (!readInt("  Account Number: ", &accNo)) {
        return 0;
    }
    int idx = findAccountIndex(ledger, accNo);
    if (idx < 0) {
        printf("  [Error] Account %d not found.\n", accNo);
        return 1;
    }

    Account *acc = &ledger->accounts[idx];
    double minBal = getMinimumBalance(acc->accountType);
    double maxWithdrawable = normalizeMoney(acc->balance - minBal);
    if (maxWithdrawable < 0.0) {
        maxWithdrawable = 0.0;
    }
    printf("  Account: %d (%s) | Type: %s | Balance: Rs. %.2f | Min Balance: Rs. %.2f | Max Withdrawable: Rs. %.2f\n",
           acc->accountNumber, acc->holderName, acc->accountType,
           acc->balance, minBal, maxWithdrawable);

    double amount = 0.0;
    if (!readAmount("  Withdrawal Amount (Rs.): ", &amount, 0)) {
        return 0;
    }

    if ((acc->balance - amount) + EPS < minBal) {
        printf("  [Rejected] Withdrawal violates minimum balance rule.\n");
        printf("    Current Balance : Rs. %.2f\n", acc->balance);
        printf("    Requested Amount: Rs. %.2f\n", amount);
        printf("    Minimum Required: Rs. %.2f (%s)\n", minBal, acc->accountType);
        printf("    Max Withdrawable: Rs. %.2f\n", maxWithdrawable);
        return 1;
    }

    struct Date txnDate;
    if (!readDate("  Transaction Date (DD/MM/YYYY): ", &txnDate)) {
        return 0;
    }

    acc->balance = normalizeMoney(acc->balance - amount);
    if (compareDates(txnDate, acc->lastTxnDate) >= 0) {
        acc->lastTxnDate = txnDate;
    }

    recordTransaction(ledger,
                      acc->accountNumber,
                      0,
                      "WITHDRAW",
                      amount,
                      acc->balance,
                      txnDate,
                      "Cash withdrawal");

    char dateStr[16];
    formatDate(acc->lastTxnDate, dateStr, sizeof(dateStr));
    printf("\n  [Success] Withdrew Rs. %.2f from Account %d (%s).\n",
           amount, acc->accountNumber, acc->holderName);
    printf("    Updated Balance: Rs. %.2f | Last Txn Date: %s\n",
           acc->balance, dateStr);
    return 1;
}

static int transferFunds(BankLedger *ledger) {
    printf("\n--- Transfer Funds ---\n");
    if (ledger->accountCount < 2) {
        printf("  [Info] At least two accounts are required to transfer funds.\n");
        return 1;
    }

    int fromAccNo = 0;
    if (!readInt("  Source Account Number: ", &fromAccNo)) {
        return 0;
    }
    int fromIdx = findAccountIndex(ledger, fromAccNo);
    if (fromIdx < 0) {
        printf("  [Error] Source account %d not found.\n", fromAccNo);
        return 1;
    }

    int toAccNo = 0;
    if (!readInt("  Destination Account Number: ", &toAccNo)) {
        return 0;
    }
    int toIdx = findAccountIndex(ledger, toAccNo);
    if (toIdx < 0) {
        printf("  [Error] Destination account %d not found.\n", toAccNo);
        return 1;
    }
    if (fromIdx == toIdx) {
        printf("  [Error] Source and destination accounts must be different.\n");
        return 1;
    }

    Account *src = &ledger->accounts[fromIdx];
    Account *dst = &ledger->accounts[toIdx];
    double srcMinBal = getMinimumBalance(src->accountType);
    double maxTransfer = normalizeMoney(src->balance - srcMinBal);
    if (maxTransfer < 0.0) {
        maxTransfer = 0.0;
    }
    printf("  From: %d (%s, %s) | Balance: Rs. %.2f | Max Transferable: Rs. %.2f\n",
           src->accountNumber, src->holderName, src->accountType,
           src->balance, maxTransfer);
    printf("  To  : %d (%s, %s) | Balance: Rs. %.2f\n",
           dst->accountNumber, dst->holderName, dst->accountType, dst->balance);

    double amount = 0.0;
    if (!readAmount("  Transfer Amount (Rs.): ", &amount, 0)) {
        return 0;
    }

    if ((src->balance - amount) + EPS < srcMinBal) {
        printf("  [Rejected] Transfer violates source minimum balance rule.\n");
        printf("    Source Balance  : Rs. %.2f\n", src->balance);
        printf("    Minimum Required: Rs. %.2f (%s)\n", srcMinBal, src->accountType);
        printf("    Max Transferable: Rs. %.2f\n", maxTransfer);
        return 1;
    }

    struct Date txnDate;
    if (!readDate("  Transaction Date (DD/MM/YYYY): ", &txnDate)) {
        return 0;
    }

    /* Update both accounts atomically after all validations pass */
    src->balance = normalizeMoney(src->balance - amount);
    dst->balance = normalizeMoney(dst->balance + amount);
    if (compareDates(txnDate, src->lastTxnDate) >= 0) {
        src->lastTxnDate = txnDate;
    }
    if (compareDates(txnDate, dst->lastTxnDate) >= 0) {
        dst->lastTxnDate = txnDate;
    }

    char outNote[MAX_NOTE_LEN];
    char inNote[MAX_NOTE_LEN];
    snprintf(outNote, sizeof(outNote), "To Acc %d", dst->accountNumber);
    snprintf(inNote, sizeof(inNote), "From Acc %d", src->accountNumber);

    recordTransaction(ledger,
                      src->accountNumber,
                      dst->accountNumber,
                      "TRANSFER OUT",
                      amount,
                      src->balance,
                      txnDate,
                      outNote);
    recordTransaction(ledger,
                      dst->accountNumber,
                      src->accountNumber,
                      "TRANSFER IN",
                      amount,
                      dst->balance,
                      txnDate,
                      inNote);

    printf("\n  [Success] Transferred Rs. %.2f from Account %d to Account %d.\n",
           amount, src->accountNumber, dst->accountNumber);
    printf("    Account %d Balance: Rs. %.2f\n", src->accountNumber, src->balance);
    printf("    Account %d Balance: Rs. %.2f\n", dst->accountNumber, dst->balance);
    return 1;
}

static int listAccountsBelowThreshold(const BankLedger *ledger) {
    printf("\n--- List Accounts Below Threshold ---\n");
    if (ledger->accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return 1;
    }

    double threshold = 0.0;
    if (!readAmount("  Balance Threshold (Rs.): ", &threshold, 1)) {
        return 0;
    }

    int matches = 0;
    printf("\n  Accounts with balance strictly below Rs. %.2f:\n", threshold);
    for (int i = 0; i < ledger->accountCount; i++) {
        if (ledger->accounts[i].balance + EPS < threshold) {
            if (matches == 0) {
                printAccountHeader();
            }
            printAccountRow(&ledger->accounts[i]);
            matches++;
        }
    }

    if (matches == 0) {
        printf("  [Info] No accounts found below Rs. %.2f.\n", threshold);
    } else {
        printAccountFooter();
        printf("  Total matching accounts: %d\n", matches);
    }
    return 1;
}

static void listAllAccounts(const BankLedger *ledger) {
    printf("\n--- All Bank Accounts ---\n");
    if (ledger->accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return;
    }

    double totalBalance = 0.0;
    printAccountHeader();
    for (int i = 0; i < ledger->accountCount; i++) {
        printAccountRow(&ledger->accounts[i]);
        totalBalance += ledger->accounts[i].balance;
    }
    printAccountFooter();
    printf("  Total Accounts: %d | Combined Balance: Rs. %.2f\n",
           ledger->accountCount, normalizeMoney(totalBalance));
}

static int viewAccountDetails(const BankLedger *ledger) {
    printf("\n--- View Account Details & History ---\n");
    if (ledger->accountCount == 0) {
        printf("  [Info] No accounts exist yet.\n");
        return 1;
    }

    int accNo = 0;
    if (!readInt("  Account Number: ", &accNo)) {
        return 0;
    }
    int idx = findAccountIndex(ledger, accNo);
    if (idx < 0) {
        printf("  [Error] Account %d not found.\n", accNo);
        return 1;
    }

    const Account *acc = &ledger->accounts[idx];
    double minBal = getMinimumBalance(acc->accountType);
    double available = normalizeMoney(acc->balance - minBal);
    if (available < 0.0) {
        available = 0.0;
    }
    char dateStr[16];
    formatDate(acc->lastTxnDate, dateStr, sizeof(dateStr));

    printf("\n  Account Number  : %d\n", acc->accountNumber);
    printf("  Holder Name     : %s\n", acc->holderName);
    printf("  Account Type    : %s\n", acc->accountType);
    printf("  Current Balance : Rs. %.2f\n", acc->balance);
    printf("  Minimum Balance : Rs. %.2f\n", minBal);
    printf("  Withdrawable    : Rs. %.2f\n", available);
    printf("  Last Txn Date   : %s\n", dateStr);

    printf("\n  Account Transaction History:\n");
    int count = 0;
    for (int i = 0; i < ledger->transactionCount; i++) {
        if (ledger->transactions[i].accountNumber == accNo) {
            if (count == 0) {
                printLedgerHeader();
            }
            printLedgerRow(&ledger->transactions[i]);
            count++;
        }
    }
    if (count == 0) {
        printf("  [Info] No transactions recorded for Account %d.\n", accNo);
    } else {
        printLedgerFooter();
        printf("  Transactions shown: %d\n", count);
    }
    return 1;
}

static void viewFullLedger(const BankLedger *ledger) {
    printf("\n--- Complete Transaction Ledger ---\n");
    if (ledger->transactionCount == 0) {
        printf("  [Info] No transactions recorded yet.\n");
        return;
    }

    printLedgerHeader();
    for (int i = 0; i < ledger->transactionCount; i++) {
        printLedgerRow(&ledger->transactions[i]);
    }
    printLedgerFooter();
    printf("  Total Transactions: %d\n", ledger->transactionCount);
}

static void printMenu(void) {
    printf("\n==================================================\n");
    printf("       BANK ACCOUNT & TRANSACTION LEDGER          \n");
    printf("==================================================\n");
    printf("  1. Open New Account\n");
    printf("  2. Deposit Funds\n");
    printf("  3. Withdraw Funds\n");
    printf("  4. Transfer Funds Between Accounts\n");
    printf("  5. List Accounts Below Threshold\n");
    printf("  6. View All Accounts\n");
    printf("  7. View Account Details & History\n");
    printf("  8. View Full Transaction Ledger\n");
    printf("  0. Exit\n");
    printf("--------------------------------------------------\n");
}

int main(void) {
    BankLedger ledger;
    initLedger(&ledger);

    int running = 1;
    while (running) {
        printMenu();
        int choice = -1;
        if (!readInt("Enter your choice: ", &choice)) {
            printf("\nEnd of input detected. Exiting.\n");
            break;
        }

        int ok = 1;
        switch (choice) {
            case 1:
                ok = openAccount(&ledger);
                break;
            case 2:
                ok = depositFunds(&ledger);
                break;
            case 3:
                ok = withdrawFunds(&ledger);
                break;
            case 4:
                ok = transferFunds(&ledger);
                break;
            case 5:
                ok = listAccountsBelowThreshold(&ledger);
                break;
            case 6:
                listAllAccounts(&ledger);
                break;
            case 7:
                ok = viewAccountDetails(&ledger);
                break;
            case 8:
                viewFullLedger(&ledger);
                break;
            case 0:
                printf("\nThank you for using Bank Account & Transaction Ledger. Goodbye!\n");
                running = 0;
                break;
            default:
                printf("  [Error] Invalid option '%d'. Please enter 0-8.\n", choice);
                break;
        }

        if (!ok) {
            printf("\nEnd of input detected. Exiting.\n");
            break;
        }
    }

    return 0;
}
