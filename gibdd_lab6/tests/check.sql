-- Проверка ограничений. Все тестовые изменения откатываются.
BEGIN;

INSERT INTO departments (id, name, address, phone) OVERRIDING SYSTEM VALUE
VALUES (-1, 'Тестовое подразделение', 'Тестовый адрес', '70000000098');
INSERT INTO inspectors (id, department_id, full_name, rank, badge_number) OVERRIDING SYSTEM VALUE
VALUES (-1, -1, 'Тестовый инспектор', 'лейтенант', 'TEST-001');
INSERT INTO persons (id, full_name, driver_license, phone, address) OVERRIDING SYSTEM VALUE
VALUES (-1, 'Тестовый водитель', '9999999999', '79999999998', 'Тестовый адрес');
INSERT INTO vehicle_categories (id, name, description) OVERRIDING SYSTEM VALUE
VALUES (-1, 'Тестовая категория', 'Для проверки');
INSERT INTO vehicles (id, owner_id, category_id, registration_number, vin, make_model, manufacture_year)
OVERRIDING SYSTEM VALUE
VALUES (-1, -1, -1, 'ТЕСТ 001', 'TEST1234567890123', 'Тестовая машина', 2020);
INSERT INTO violation_types (id, code, name, description, base_fine) OVERRIDING SYSTEM VALUE
VALUES (-1, 'TEST', 'Тестовое нарушение', 'Для проверки ограничений', 1000);
INSERT INTO violations (id, vehicle_id, driver_id, inspector_id, violation_type_id,
                        occurred_at, location, fine_amount, due_date)
OVERRIDING SYSTEM VALUE
VALUES (-1, -1, -1, -1, -1, '2026-01-01 10:00', 'Тестовая улица', 1000, '2026-03-01');

DO $$
BEGIN
    INSERT INTO payments (violation_id, amount, payment_method)
    VALUES (-1, 600, 'Карта');

    BEGIN
        INSERT INTO payments (violation_id, amount, payment_method)
        VALUES (-1, 500, 'Банк');
        RAISE EXCEPTION 'Не удалось обнаружить переплату по постановлению';
    EXCEPTION WHEN check_violation THEN
        RAISE NOTICE 'Триггер запретил превышение суммы штрафа';
    END;

    BEGIN
        INSERT INTO persons (full_name, driver_license, phone, address)
        VALUES ('Некорректный водитель', '123', '79000000099', 'Тестовый адрес');
        RAISE EXCEPTION 'Не удалось обнаружить некорректный номер удостоверения';
    EXCEPTION WHEN check_violation THEN
        RAISE NOTICE 'Проверка формата водительского удостоверения работает';
    END;

    RAISE NOTICE 'Проверка ограничений завершена';
END;
$$;

ROLLBACK;
