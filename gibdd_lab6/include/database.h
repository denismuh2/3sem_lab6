#pragma once

#include <libpq-fe.h>
#include <string>
#include <vector>

class Database {
public:
    Database();
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void Query(const std::string& sql,
               const std::vector<std::string>& params = {},
               const std::string& empty = "Нет данных.");

private:
    PGconn* connection_ = nullptr;
};
