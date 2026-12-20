#include "database.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace std;

Database::Database() {
    // Параметры подключения libpq считывает из PGHOST, PGPORT, PGUSER, PGPASSWORD.
    connection_ = PQconnectdb("dbname=laba6_gibdd connect_timeout=5 client_encoding=UTF8");
    if (!connection_ || PQstatus(connection_) != CONNECTION_OK) {
        string error = connection_ ? PQerrorMessage(connection_) : "Не удалось выделить подключение libpq.";
        if (connection_) {
            PQfinish(connection_);
            connection_ = nullptr;
        }
        throw runtime_error("Не удалось подключиться к базе laba6_gibdd. Проверь PostgreSQL и выполни make setup.\n" + error);
    }
}

Database::~Database() {
    if (connection_) {
        PQfinish(connection_);
    }
}

// Количество UTF-8 символов для аккуратного вывода таблиц в консоль.
static int Width(const string& text) {
    int width = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) {
            ++width;
        }
    }
    return width;
}

static string Value(PGresult* result, int row, int column) {
    if (row == -1) return PQfname(result, column);
    if (PQgetisnull(result, row, column)) return "—";
    return PQgetvalue(result, row, column);
}

static void PrintTable(PGresult* result) {
    const int rows = PQntuples(result);
    const int columns = PQnfields(result);
    vector<int> widths(columns, 0);

    for (int i = -1; i < rows; ++i) {
        for (int j = 0; j < columns; ++j) {
            widths[j] = max(widths[j], Width(Value(result, i, j)));
        }
    }

    for (int i = -1; i < rows; ++i) {
        for (int j = 0; j < columns; ++j) {
            const string value = Value(result, i, j);
            cout << value << string(widths[j] - Width(value), ' ');
            if (j + 1 < columns) cout << " | ";
        }
        cout << '\n';
        if (i == -1) {
            for (int j = 0; j < columns; ++j) {
                cout << string(widths[j], '-') << (j + 1 < columns ? "-+-" : "\n");
            }
        }
    }
}

void Database::Query(const string& sql, const vector<string>& params, const string& empty) {
    vector<const char*> values;
    values.reserve(params.size());
    for (const string& param : params) values.push_back(param.c_str());

    // Значения передаются отдельно от SQL-текста: это защищает от SQL-инъекций.
    PGresult* result = PQexecParams(connection_, sql.c_str(), static_cast<int>(values.size()),
                                    nullptr, values.empty() ? nullptr : values.data(),
                                    nullptr, nullptr, 0);
    if (!result) throw runtime_error(PQerrorMessage(connection_));

    const ExecStatusType status = PQresultStatus(result);
    if (status != PGRES_TUPLES_OK) {
        string error = PQresultErrorMessage(result);
        const char* code = PQresultErrorField(result, PG_DIAG_SQLSTATE);
        if (code && string(code) == "23505") error = "Нарушено ограничение уникальности: такая запись уже существует.";
        if (code && string(code) == "23514") error = "Нарушено ограничение CHECK или ограничение суммы платежей.";
        PQclear(result);
        throw runtime_error(error);
    }

    if (PQntuples(result) == 0) cout << empty << endl;
    else PrintTable(result);
    PQclear(result);
}
