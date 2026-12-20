#include "gibdd.h"

#include <climits>
#include <cctype>
#include <iostream>
#include <stdexcept>

using namespace std;

static string ReadDigits(const string& prompt, size_t length, const string& label) {
    const string value = ReadText(prompt);
    if (value.size() != length || value.find_first_not_of("0123456789") != string::npos) {
        throw invalid_argument(label + ": требуется ровно " + to_string(length) + " цифр.");
    }
    return value;
}

static string ReadVin() {
    string vin = ReadText("VIN (17 символов, латинские буквы и цифры): ");
    for (char& c : vin) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    if (vin.size() != 17) throw invalid_argument("VIN должен содержать 17 символов.");
    for (char c : vin) {
        if (!((c >= 'A' && c <= 'H') || (c >= 'J' && c <= 'N') ||
              (c >= 'P' && c <= 'R') || (c >= 'S' && c <= 'Z') ||
              (c >= '0' && c <= '9'))) {
            throw invalid_argument("VIN содержит недопустимый символ (I, O и Q не используются).");
        }
    }
    return vin;
}

static string ReadPhone() {
    const string phone = ReadDigits("Телефон (11 цифр, начиная с 7): ", 11, "Телефон");
    if (phone[0] != '7') throw invalid_argument("Телефон должен начинаться с цифры 7.");
    return phone;
}

static void AddPerson(Database& db) {
    const string name = ReadText("ФИО водителя: ");
    const string license = ReadDigits("Водительское удостоверение (10 цифр): ", 10, "Удостоверение");
    const string phone = ReadPhone();
    const string address = ReadText("Адрес: ");
    db.Query(R"SQL(
        INSERT INTO persons (full_name, driver_license, phone, address)
        VALUES ($1, $2, $3, $4)
        RETURNING id AS "Новый ID", full_name AS "ФИО", driver_license AS "Удостоверение"
    )SQL", {name, license, phone, address});
}

static void AddVehicle(Database& db) {
    db.Query("SELECT id AS \"ID\", name AS \"Категория\" FROM vehicle_categories ORDER BY id");
    const int category = ReadNumber("ID категории: ", 1, INT_MAX);
    const int owner = ReadNumber("ID владельца (список в пункте 2): ", 1, INT_MAX);
    const string plate = ReadText("Государственный регистрационный знак: ");
    const string vin = ReadVin();
    const string model = ReadText("Марка и модель: ");
    const int year = ReadNumber("Год выпуска: ", 1900, 2100);

    db.Query(R"SQL(
        INSERT INTO vehicles (owner_id, category_id, registration_number, vin, make_model, manufacture_year)
        SELECT p.id, c.id, $3, $4, $5, $6
        FROM persons p CROSS JOIN vehicle_categories c
        WHERE p.id = $1 AND c.id = $2
        RETURNING id AS "Новое ТС", registration_number AS "Госномер", make_model AS "Модель"
    )SQL", {to_string(owner), to_string(category), plate, vin, model, to_string(year)},
        "ТС не добавлено: проверь ID владельца и категории.");
}

static void AddViolation(Database& db) {
    db.Query("SELECT id AS \"ID\", full_name AS \"Инспектор\", badge_number AS \"Жетон\" FROM inspectors ORDER BY id");
    db.Query("SELECT id AS \"ID\", name AS \"Тип нарушения\", base_fine AS \"Учебный штраф, руб.\" FROM violation_types ORDER BY id");

    const int vehicle = ReadNumber("ID транспортного средства (пункт 1): ", 1, INT_MAX);
    const int driver = ReadNumber("ID водителя (пункт 2): ", 1, INT_MAX);
    const int inspector = ReadNumber("ID инспектора: ", 1, INT_MAX);
    const int type = ReadNumber("ID типа нарушения: ", 1, INT_MAX);
    const string location = ReadText("Место нарушения: ");

    db.Query(R"SQL(
        INSERT INTO violations (vehicle_id, driver_id, inspector_id, violation_type_id,
                                location, fine_amount, due_date)
        SELECT v.id, p.id, i.id, t.id, $5, t.base_fine, CURRENT_DATE + 60
        FROM vehicles v
        CROSS JOIN persons p
        CROSS JOIN inspectors i
        CROSS JOIN violation_types t
        WHERE v.id = $1 AND p.id = $2 AND i.id = $3 AND t.id = $4
        RETURNING id AS "Постановление", vehicle_id AS "ТС", driver_id AS "Водитель",
                  fine_amount AS "Сумма, руб.", due_date AS "Оплатить до"
    )SQL", {to_string(vehicle), to_string(driver), to_string(inspector), to_string(type), location},
        "Постановление не создано: проверь введённые ID.");
}

static void AddPayment(Database& db) {
    const int violation = ReadNumber("Номер постановления (пункт 2): ", 1, INT_MAX);
    const int amount = ReadNumber("Сумма платежа в рублях: ", 1, INT_MAX);
    cout << "Способ оплаты: 1 — Карта, 2 — Наличные, 3 — Банк\n";
    const int method = ReadNumber("Выбор: ", 1, 3);
    const string methods[] = {"Карта", "Наличные", "Банк"};
    const string reference = ReadText("Номер/комментарий платежа: ");

    db.Query(R"SQL(
        INSERT INTO payments (violation_id, amount, payment_method, payment_reference)
        SELECT x.id, $2::numeric, $3, $4
        FROM violations x
        WHERE x.id = $1
          AND $2::numeric <= x.fine_amount - COALESCE(
              (SELECT SUM(p.amount) FROM payments p WHERE p.violation_id = x.id), 0)
        RETURNING id AS "Платёж", violation_id AS "Постановление",
                  amount AS "Сумма, руб.", payment_method AS "Способ"
    )SQL", {to_string(violation), to_string(amount), methods[method - 1], reference},
        "Платёж не добавлен: постановление не найдено или сумма превышает остаток штрафа.");
}

static void ChangePhone(Database& db) {
    const int id = ReadNumber("ID водителя: ", 1, INT_MAX);
    const string phone = ReadPhone();
    db.Query(R"SQL(
        UPDATE persons SET phone = $2
        WHERE id = $1
        RETURNING id AS "ID", full_name AS "Водитель", phone AS "Новый телефон"
    )SQL", {to_string(id), phone}, "Водитель не найден.");
}

void ChangeData(Database& db, int number) {
    switch (number) {
        case 11: AddPerson(db); break;
        case 12: AddVehicle(db); break;
        case 13: AddViolation(db); break;
        case 14: AddPayment(db); break;
        case 15: ChangePhone(db); break;
    }
}
