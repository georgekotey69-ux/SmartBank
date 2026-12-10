#include <stdio.h>
#include <string.h>
#include "register.h"
#include <bcrypt.h>
#include "validate.h"
#include "hash.h"

/* checks if something is already in the database, like an email */
static int already_there(Database *db, const char *sql, const char *value)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLLEN len;
    SQLINTEGER count = 0;
    int result = -1;

    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, value, &nts);

    if (worked(SQLExecDirect(stmt, (SQLCHAR *)sql, SQL_NTS)) && worked(SQLFetch(stmt)))
    {
        SQLGetData(stmt, 1, SQL_C_SLONG, &count, 0, &len);
        result = count > 0;
    }
    else
    {
        show_error(stmt);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return result;
}

/* picks 10 random digits for the account number */
static int make_account_number(char *out)
{
    unsigned char bytes[10];
    int i;

    if (BCryptGenRandom(NULL, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return 0;

    out[0] = '1' + bytes[0] % 9;

    for (i = 1; i < 10; i++)
        out[i] = '0' + bytes[i] % 10;

    out[10] = '\0';
    return 1;
}

int register_user(Database *db, const char *firstName, const char *middleName,
                  const char *lastName, const char *dateOfBirth, const char *email,
                  const char *password, char *accountNumber)
{
    SQLHSTMT stmt;
    SQLLEN nts = SQL_NTS;
    SQLLEN nothing = SQL_NULL_DATA;
    SQLLEN len;
    SQLINTEGER userId = 0;
    char hash[HASH_SIZE];
    int found;
    int tries;

    /* step 1: check what the person typed */
    if (!validate_name(firstName) || !validate_name(lastName) ||
        (middleName[0] != '\0' && !validate_name(middleName)) ||
        !validate_date(dateOfBirth) ||
        !validate_email(email) || !validate_password(password))
        return REGISTER_BAD_INPUT;

            /* too young */
    if (!validate_adult(dateOfBirth))
        return REGISTER_UNDERAGE;

            /* step 2: is the email already used */
    found = already_there(db, "SELECT COUNT(*) FROM Users WHERE Email = ?", email);
    if (found < 0)
        return REGISTER_ERROR;
    if (found)
        return REGISTER_EMAIL_TAKEN;

            /* step 3: scramble the password */
    if (!hash_password(password, hash))
        return REGISTER_ERROR;

            /* step 4: find an account number nobody has */
    for (tries = 0; tries < 10; tries++)
    {
        if (!make_account_number(accountNumber))
            return REGISTER_ERROR;

        found = already_there(db, "SELECT COUNT(*) FROM Accounts WHERE AccountNumber = ?", accountNumber);
        if (found < 0)
            return REGISTER_ERROR;
        if (!found)
            break;
    }

    if (found)
        return REGISTER_ERROR;

            /* autosave off, so the two saves are one package */
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);

        /* step 5: save the person */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, firstName, &nts);
    bind_text(stmt, 2, middleName, middleName[0] == '\0' ? &nothing : &nts);
    bind_text(stmt, 3, lastName, &nts);
    bind_text(stmt, 4, dateOfBirth, &nts);
    bind_text(stmt, 5, email, &nts);
    bind_text(stmt, 6, hash, &nts);

    if (!worked(SQLExecDirect(stmt,
            (SQLCHAR *)"INSERT INTO Users (FirstName, MiddleName, LastName, DateOfBirth, Email, PasswordHash, CreatedAt, Status) "
                       "OUTPUT INSERTED.UserId VALUES (?, ?, ?, ?, ?, ?, SYSDATETIME(), 'Active')",
            SQL_NTS)) || !worked(SQLFetch(stmt)))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
                /* it failed, so undo everything */
        end_work(db, 0);
        return REGISTER_ERROR;
    }

        /* get the new UserId the database made */
    SQLGetData(stmt, 1, SQL_C_SLONG, &userId, 0, &len);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

        /* save the account for that person, starts with 0 money */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &userId, 0, NULL);
    bind_text(stmt, 2, accountNumber, &nts);

    if (!worked(SQLExecDirect(stmt,
            (SQLCHAR *)"INSERT INTO Accounts (UserID, AccountNumber, Balance, CreatedDate, Status) "
                       "VALUES (?, ?, 0, SYSDATETIME(), 'Active')",
            SQL_NTS)))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        end_work(db, 0);
        return REGISTER_ERROR;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        /* all good, keep both saves */
    end_work(db, 1);
    return REGISTER_OK;
}