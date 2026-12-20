// Лабораторная работа №6. База данных ГИБДД.

#include "gibdd.h"

#include <iostream>
#include <stdexcept>

using namespace std;

string ReadText(const string& prompt) {
    cout << prompt;
    string value;
    if (!getline(cin, value)) throw runtime_error("Ввод завершён.");

    const size_t first = value.find_first_not_of(" \t\r");
    if (first == string::npos) throw invalid_argument("Пустая строка.");
    const size_t last = value.find_last_not_of(" \t\r");
    return value.substr(first, last - first + 1);
}

int ReadNumber(const string& prompt, int minimum, int maximum) {
    const string text = ReadText(prompt);
    long long value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') throw invalid_argument("Нужно ввести целое неотрицательное число.");
        value = value * 10 + (c - '0');
        if (value > maximum) break;
    }
    if (value < minimum || value > maximum) {
        throw invalid_argument("Допустимое значение: от " + to_string(minimum) + " до " + to_string(maximum) + ".");
    }
    return static_cast<int>(value);
}

static void ShowMenu() {
    cout << "\n БД ГИБДД \n"
         << " 1. Реестр транспортных средств\n"
         << " 2. Постановления и состояние оплаты\n"
         << " 3. История нарушений водителя\n"
         << " 4. Просроченные штрафы\n"
         << " 5. Статистика по видам нарушений\n"
         << " 6. Сводка по подразделениям\n"
         << " 7. Водители с повторными нарушениями\n"
         << " 8. Транспорт без нарушений\n"
         << " 9. Платежи по дням\n"
         << "10. Рейтинг инспекторов\n"
         << "\n---------- Изменение данных ----------\n"
         << "11. Добавить водителя\n"
         << "12. Добавить транспортное средство\n"
         << "13. Зарегистрировать нарушение\n"
         << "14. Зарегистрировать оплату штрафа\n"
         << "15. Изменить телефон водителя\n"
         << "16. Показать меню\n"
         << " 0. Выход\n";
}

int main() {
    try {
        Database db;
        ShowMenu();
        while (true) {
            try {
                const int choice = ReadNumber("\nВыбор: ", 0, 16);
                if (choice == 0) break;
                if (choice == 16) ShowMenu();
                else if (choice <= 10) ShowQuery(db, choice);
                else ChangeData(db, choice);
            } catch (const exception& error) {
                if (!cin) break;
                cout << "Ошибка: " << error.what() << endl;
            }
        }
    } catch (const exception& error) {
        cerr << error.what() << endl;
        return 1;
    }
    return 0;
}
