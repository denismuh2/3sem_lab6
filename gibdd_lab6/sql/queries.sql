-- Десять различных запросов к БД laba6_gibdd.

-- 1. Реестр транспортных средств с владельцами и категориями (INNER JOIN).
SELECT v.id AS "ID", v.registration_number AS "Госномер",
       v.make_model AS "Марка и модель", c.name AS "Категория",
       p.full_name AS "Владелец", v.manufacture_year AS "Год"
FROM vehicles v
JOIN persons p ON p.id = v.owner_id
JOIN vehicle_categories c ON c.id = v.category_id
ORDER BY v.id;

-- 2. Постановления и состояние оплаты (LEFT JOIN + GROUP BY + CASE).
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
ORDER BY x.occurred_at DESC, x.id DESC;

-- 3. История нарушений выбранного водителя (вместо 1 можно указать другой ID).
SELECT x.id AS "Постановление", x.occurred_at AS "Дата", v.registration_number AS "Госномер",
       vt.name AS "Нарушение", x.location AS "Место", x.fine_amount AS "Штраф, руб."
FROM violations x
JOIN vehicles v ON v.id = x.vehicle_id
JOIN violation_types vt ON vt.id = x.violation_type_id
WHERE x.driver_id = 1
ORDER BY x.occurred_at DESC;

-- 4. Неоплаченные и частично оплаченные штрафы с просроченным сроком.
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
ORDER BY x.due_date, x.id;

-- 5. Статистика по видам нарушений; LEFT JOIN сохраняет типы без нарушений.
SELECT vt.code AS "Код", vt.name AS "Вид нарушения",
       COUNT(x.id) AS "Количество", COALESCE(SUM(x.fine_amount), 0) AS "Начислено, руб."
FROM violation_types vt
LEFT JOIN violations x ON x.violation_type_id = vt.id
GROUP BY vt.id, vt.code, vt.name
ORDER BY COUNT(x.id) DESC, vt.name;

-- 6. Сводка по подразделениям: число постановлений и полученные платежи.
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
ORDER BY d.id;

-- 7. Водители с двумя и более зарегистрированными нарушениями (HAVING).
SELECT p.id AS "ID", p.full_name AS "Водитель", COUNT(x.id) AS "Нарушений"
FROM persons p
JOIN violations x ON x.driver_id = p.id
GROUP BY p.id, p.full_name
HAVING COUNT(x.id) >= 2
ORDER BY COUNT(x.id) DESC, p.full_name;

-- 8. Транспортные средства, по которым ещё не зарегистрировано нарушений.
SELECT v.id AS "ID", v.registration_number AS "Госномер",
       v.make_model AS "ТС", p.full_name AS "Владелец"
FROM vehicles v
JOIN persons p ON p.id = v.owner_id
WHERE NOT EXISTS (SELECT 1 FROM violations x WHERE x.vehicle_id = v.id)
ORDER BY v.id;

-- 9. Сумма и средний размер платежей по дням (агрегатные функции).
SELECT paid_at::date AS "Дата", COUNT(*) AS "Платежей",
       SUM(amount) AS "Получено, руб.", ROUND(AVG(amount), 2) AS "Средний платёж, руб."
FROM payments
GROUP BY paid_at::date
ORDER BY paid_at::date;

-- 10. Рейтинг инспекторов по числу оформленных постановлений.
SELECT i.badge_number AS "Жетон", i.full_name AS "Инспектор",
       d.name AS "Подразделение", COUNT(x.id) AS "Постановлений"
FROM inspectors i
JOIN departments d ON d.id = i.department_id
LEFT JOIN violations x ON x.inspector_id = i.id
GROUP BY i.id, i.badge_number, i.full_name, d.name
ORDER BY COUNT(x.id) DESC, i.full_name
LIMIT 5;
