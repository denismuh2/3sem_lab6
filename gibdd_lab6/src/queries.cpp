#include "gibdd.h"

#include <climits>

using namespace std;

// 1. Реестр ТС с владельцами и категориями.
static void ShowVehicles(Database& db) {
    db.Query(R"SQL(
        SELECT v.id AS "ID", v.registration_number AS "Госномер",
               v.make_model AS "Марка и модель", c.name AS "Категория",
               p.full_name AS "Владелец", v.manufacture_year AS "Год"
        FROM vehicles v
        JOIN persons p ON p.id = v.owner_id
        JOIN vehicle_categories c ON c.id = v.category_id
        ORDER BY v.id
    )SQL");
}

// 2. Постановления и состояние оплаты.
static void ShowViolations(Database& db) {
    db.Query(R"SQL(
        SELECT x.id AS "Постановление", p.full_name AS "Водитель",
               vt.name AS "Нарушение", x.fine_amount AS "Штраф, руб.",
               COALESCE(SUM(pay.amount), 0) AS "Оплачено, руб.",
               x.fine_amount - COALESCE(SUM(pay.amount), 0) AS "Остаток, руб.",
               CASE WHEN COALESCE(SUM(pay.amount), 0) = 0 THEN 'Не оплачено'
                    WHEN SUM(pay.amount) >= x.fine_amount THEN 'Оплачено'
                    ELSE 'Частично оплачено' END AS "Статус"
        FROM violations x
        JOIN persons p ON p.id = x.driver_id
        JOIN violation_types vt ON vt.id = x.violation_type_id
        LEFT JOIN payments pay ON pay.violation_id = x.id
        GROUP BY x.id, p.full_name, vt.name, x.fine_amount, x.occurred_at
        ORDER BY x.occurred_at DESC, x.id DESC
    )SQL");
}

// 3. История нарушений выбранного водителя.
static void ShowDriverHistory(Database& db) {
    const int id = ReadNumber("ID водителя (список в пункте 2 или 7): ", 1, INT_MAX);
    db.Query(R"SQL(
        SELECT x.id AS "Постановление", x.occurred_at AS "Дата",
               v.registration_number AS "Госномер", vt.name AS "Нарушение",
               x.location AS "Место", x.fine_amount AS "Штраф, руб."
        FROM violations x
        JOIN vehicles v ON v.id = x.vehicle_id
        JOIN violation_types vt ON vt.id = x.violation_type_id
        WHERE x.driver_id = $1
        ORDER BY x.occurred_at DESC
    )SQL", {to_string(id)}, "У этого водителя нарушений нет или ID не существует.");
}

// 4. Просроченные неоплаченные и частично оплаченные постановления.
static void ShowDebts(Database& db) {
    db.Query(R"SQL(
        SELECT x.id AS "Постановление", p.full_name AS "Водитель",
               x.due_date AS "Срок оплаты", x.fine_amount AS "Штраф, руб.",
               COALESCE(pay.paid, 0) AS "Оплачено, руб.",
               x.fine_amount - COALESCE(pay.paid, 0) AS "Долг, руб."
        FROM violations x
        JOIN persons p ON p.id = x.driver_id
        LEFT JOIN (
            SELECT violation_id, SUM(amount) AS paid
            FROM payments GROUP BY violation_id
        ) pay ON pay.violation_id = x.id
        WHERE x.due_date < CURRENT_DATE
          AND COALESCE(pay.paid, 0) < x.fine_amount
        ORDER BY x.due_date, x.id
    )SQL", {}, "Просроченной задолженности нет.");
}

// 5. Количество и сумма штрафов по каждому виду нарушения.
static void ShowViolationStats(Database& db) {
    db.Query(R"SQL(
        SELECT vt.code AS "Код", vt.name AS "Вид нарушения",
               COUNT(x.id) AS "Количество", COALESCE(SUM(x.fine_amount), 0) AS "Начислено, руб."
        FROM violation_types vt
        LEFT JOIN violations x ON x.violation_type_id = vt.id
        GROUP BY vt.id, vt.code, vt.name
        ORDER BY COUNT(x.id) DESC, vt.name
    )SQL");
}

// 6. Сводка по подразделениям с раздельной агрегацией платежей и постановлений.
static void ShowDepartments(Database& db) {
    db.Query(R"SQL(
        WITH violation_stats AS (
            SELECT i.department_id, COUNT(x.id) AS violation_count,
                   COALESCE(SUM(x.fine_amount), 0) AS charged
            FROM inspectors i
            LEFT JOIN violations x ON x.inspector_id = i.id
            GROUP BY i.department_id
        ), payment_stats AS (
            SELECT i.department_id, COALESCE(SUM(pay.amount), 0) AS collected
            FROM inspectors i
            JOIN violations x ON x.inspector_id = i.id
            JOIN payments pay ON pay.violation_id = x.id
            GROUP BY i.department_id
        )
        SELECT d.name AS "Подразделение", COALESCE(vs.violation_count, 0) AS "Постановлений",
               COALESCE(vs.charged, 0) AS "Начислено, руб.",
               COALESCE(ps.collected, 0) AS "Получено, руб."
        FROM departments d
        LEFT JOIN violation_stats vs ON vs.department_id = d.id
        LEFT JOIN payment_stats ps ON ps.department_id = d.id
        ORDER BY d.id
    )SQL");
}

// 7. Водители с двумя и более нарушениями (GROUP BY + HAVING).
static void ShowRepeatDrivers(Database& db) {
    db.Query(R"SQL(
        SELECT p.id AS "ID", p.full_name AS "Водитель", COUNT(x.id) AS "Нарушений"
        FROM persons p
        JOIN violations x ON x.driver_id = p.id
        GROUP BY p.id, p.full_name
        HAVING COUNT(x.id) >= 2
        ORDER BY COUNT(x.id) DESC, p.full_name
    )SQL", {}, "Водителей с двумя и более нарушениями нет.");
}

// 8. Транспортные средства без зарегистрированных нарушений.
static void ShowCleanVehicles(Database& db) {
    db.Query(R"SQL(
        SELECT v.id AS "ID", v.registration_number AS "Госномер",
               v.make_model AS "ТС", p.full_name AS "Владелец"
        FROM vehicles v
        JOIN persons p ON p.id = v.owner_id
        WHERE NOT EXISTS (SELECT 1 FROM violations x WHERE x.vehicle_id = v.id)
        ORDER BY v.id
    )SQL", {}, "Для каждого транспортного средства есть запись о нарушении.");
}

// 9. Сумма и среднее значение платежей по датам.
static void ShowPaymentsByDate(Database& db) {
    db.Query(R"SQL(
        SELECT paid_at::date AS "Дата", COUNT(*) AS "Платежей",
               SUM(amount) AS "Получено, руб.", ROUND(AVG(amount), 2) AS "Средний платёж, руб."
        FROM payments
        GROUP BY paid_at::date
        ORDER BY paid_at::date
    )SQL");
}

// 10. Рейтинг инспекторов по количеству постановлений.
static void ShowInspectors(Database& db) {
    db.Query(R"SQL(
        SELECT i.badge_number AS "Жетон", i.full_name AS "Инспектор",
               d.name AS "Подразделение", COUNT(x.id) AS "Постановлений"
        FROM inspectors i
        JOIN departments d ON d.id = i.department_id
        LEFT JOIN violations x ON x.inspector_id = i.id
        GROUP BY i.id, i.badge_number, i.full_name, d.name
        ORDER BY COUNT(x.id) DESC, i.full_name
        LIMIT 5
    )SQL");
}

void ShowQuery(Database& db, int number) {
    switch (number) {
        case 1: ShowVehicles(db); break;
        case 2: ShowViolations(db); break;
        case 3: ShowDriverHistory(db); break;
        case 4: ShowDebts(db); break;
        case 5: ShowViolationStats(db); break;
        case 6: ShowDepartments(db); break;
        case 7: ShowRepeatDrivers(db); break;
        case 8: ShowCleanVehicles(db); break;
        case 9: ShowPaymentsByDate(db); break;
        case 10: ShowInspectors(db); break;
    }
}
