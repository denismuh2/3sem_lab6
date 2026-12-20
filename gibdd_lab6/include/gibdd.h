#pragma once

#include "database.h"
#include <string>

std::string ReadText(const std::string& prompt);
int ReadNumber(const std::string& prompt, int minimum, int maximum);

void ShowQuery(Database& db, int number);
void ChangeData(Database& db, int number);
