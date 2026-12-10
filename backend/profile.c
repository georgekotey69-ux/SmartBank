#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "profile.h"
#include "hash.h"
#include "validate.h"
#include "lockout.h"

/* the name, email and birth date written like 20 May 1998, and the account number */
static const char *SQL_PROFILE =
    "SELECT u.FirstName, u.LastName, u.Email, "
    "CAST(DAY(u.DateOfBirth) AS varchar(2)) + ' ' + DATENAME(month, u.DateOfBirth) + ' ' + "
    "CAST(YEAR(u.DateOfBirth) AS varchar(4)), "
    "(SELECT TOP 1 a.AccountNumber FROM Accounts a WHERE a.UserID = u.UserId) "
    "FROM Users u WHERE u.UserId = ?";

int profile_get(Database *db, int userId, ProfileData *data)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLINTEGER id = userId;
    char first[64];
    char last[64];

    /* the ? is the user number, it comes from the wristband and never from the browser */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ret = SQLExecDirect(stmt, (SQLCHAR *)SQL_PROFILE, SQL_NTS);

    if (!worked(ret))
    {
        show_error(stmt);
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return PROFILE_ERROR;
    }

    ret = SQLFetch(stmt);

    /* nobody with this number, or something broke */
    if (!worked(ret))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return PROFILE_ERROR;
    }

    get_text(stmt, 1, first, sizeof(first));
    get_text(stmt, 2, last, sizeof(last));
    get_text(stmt, 3, data->email, sizeof(data->email));
    get_text(stmt, 4, data->dobText, sizeof(data->dobText));
    get_text(stmt, 5, data->accountNumber, sizeof(data->accountNumber));
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    snprintf(data->name, sizeof(data->name), "%s %s", first, last);

    /* no birth date saved, say so instead of showing an empty line */
    if (data->dobText[0] == '\0')
        strcpy(data->dobText, "Not provided");

    /* the round picture shows the first letter of the first name and of the last name */
    data->initials[0] = isalpha((unsigned char)first[0]) ? (char)toupper((unsigned char)first[0]) : '?';
    data->initials[1] = isalpha((unsigned char)last[0]) ? (char)toupper((unsigned char)last[0]) : '\0';
    data->initials[2] = '\0';

    return PROFILE_OK;
}

int profile_change_password(Database *db, int userId, const char *current, const char *newPassword,
                            const char *keepToken)
{
    SQLHSTMT stmt;
    SQLRETURN ret;
    SQLLEN nts = SQL_NTS;
    SQLINTEGER id = userId;
    char oldHash[HASH_SIZE];
    char newHash[HASH_SIZE];
    char keepHash[TOKEN_SIZE];
    char key[20];
    int locked;
    int ok;

    /* too many wrong current passwords in a row, the person must wait, we don't even look at the password */
    snprintf(key, sizeof(key), "pw%d", userId);
    locked = lockout_is_locked(db, key);

    if (locked < 0)
        return PROFILE_ERROR;

    if (locked)
        return PROFILE_LOCKED;

    /* get the saved password of this person */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ret = SQLExecDirect(stmt,
        (SQLCHAR *)"SELECT PasswordHash FROM Users WHERE UserId = ? AND Status = 'Active'", SQL_NTS);

    if (!worked(ret) || !worked(SQLFetch(stmt)))
    {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return PROFILE_ERROR;
    }

    get_text(stmt, 1, oldHash, sizeof(oldHash));
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* the current password must be right, a wrong one is written down */
    if (!hash_verify(current, oldHash))
    {
        lockout_fail(db, key);
        return PROFILE_WRONG_CURRENT;
    }

    /* the new password must follow the same rules as when registering */
    if (!validate_password(newPassword))
        return PROFILE_WEAK;

    /* and it must really be a new one */
    if (strcmp(current, newPassword) == 0)
        return PROFILE_SAME;

    /* scramble the new password, and the wristband in use so we can tell it apart in the table */
    if (!hash_password(newPassword, newHash) || !hash_token(keepToken, keepHash))
        return PROFILE_ERROR;

    /* autosave off, so the new password and the log outs are one package */
    SQLSetConnectAttr(db->dbc, SQL_ATTR_AUTOCOMMIT, (SQLPOINTER)SQL_AUTOCOMMIT_OFF, 0);

    /* step 1: save the new scrambled password */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    bind_text(stmt, 1, newHash, &nts);
    SQLBindParameter(stmt, 2, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);

    ok = worked(SQLExecDirect(stmt, (SQLCHAR *)"UPDATE Users SET PasswordHash = ? WHERE UserId = ?", SQL_NTS));

    if (!ok)
        show_error(stmt);

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    if (!ok)
    {
        end_work(db, 0);
        return PROFILE_ERROR;
    }

    /* step 2: throw away every other wristband of this person, the one in use stays */
    SQLAllocHandle(SQL_HANDLE_STMT, db->dbc, &stmt);
    SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &id, 0, NULL);
    bind_text(stmt, 2, keepHash, &nts);

    ok = worked(SQLExecDirect(stmt, (SQLCHAR *)"DELETE FROM Sessions WHERE UserID = ? AND TokenHash <> ?", SQL_NTS));

    if (!ok)
        show_error(stmt);

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    /* both worked, keep them, if not, undo both */
    end_work(db, ok);

    /* a changed password means the wrong tries are forgotten */
    if (ok)
        lockout_clear(db, key);

    return ok ? PROFILE_OK : PROFILE_ERROR;
}