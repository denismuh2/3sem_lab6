-- Лабораторная работа №6. Учебная база данных ГИБДД.

CREATE TABLE departments (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name varchar(100) NOT NULL UNIQUE,
    address varchar(180) NOT NULL,
    phone varchar(20)
);

CREATE TABLE inspectors (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    department_id integer NOT NULL REFERENCES departments(id) ON DELETE RESTRICT,
    full_name varchar(120) NOT NULL CHECK (btrim(full_name) <> ''),
    rank varchar(60) NOT NULL,
    badge_number varchar(20) NOT NULL UNIQUE
);

CREATE TABLE persons (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    full_name varchar(120) NOT NULL CHECK (btrim(full_name) <> ''),
    driver_license varchar(10) NOT NULL UNIQUE
        CHECK (driver_license ~ '^[0-9]{10}$'),
    phone varchar(11) NOT NULL UNIQUE
        CHECK (phone ~ '^7[0-9]{10}$'),
    address varchar(180) NOT NULL
);

CREATE TABLE vehicle_categories (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name varchar(50) NOT NULL UNIQUE,
    description varchar(180)
);

CREATE TABLE vehicles (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    owner_id integer NOT NULL REFERENCES persons(id) ON DELETE RESTRICT,
    category_id integer NOT NULL REFERENCES vehicle_categories(id) ON DELETE RESTRICT,
    registration_number varchar(15) NOT NULL UNIQUE,
    vin varchar(17) NOT NULL UNIQUE
        CHECK (vin ~ '^[A-HJ-NPR-Z0-9]{17}$'),
    make_model varchar(100) NOT NULL,
    manufacture_year integer NOT NULL CHECK (manufacture_year BETWEEN 1900 AND 2100)
);

CREATE TABLE violation_types (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    code varchar(30) NOT NULL UNIQUE,
    name varchar(120) NOT NULL UNIQUE,
    description varchar(220) NOT NULL,
    base_fine numeric(10,2) NOT NULL CHECK (base_fine > 0)
);

CREATE TABLE violations (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    vehicle_id integer NOT NULL REFERENCES vehicles(id) ON DELETE RESTRICT,
    driver_id integer NOT NULL REFERENCES persons(id) ON DELETE RESTRICT,
    inspector_id integer NOT NULL REFERENCES inspectors(id) ON DELETE RESTRICT,
    violation_type_id integer NOT NULL REFERENCES violation_types(id) ON DELETE RESTRICT,
    occurred_at timestamp NOT NULL DEFAULT LOCALTIMESTAMP,
    location varchar(180) NOT NULL,
    fine_amount numeric(10,2) NOT NULL CHECK (fine_amount > 0),
    due_date date NOT NULL DEFAULT (CURRENT_DATE + 60),
    CHECK (due_date >= occurred_at::date)
);

CREATE TABLE payments (
    id integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    violation_id integer NOT NULL REFERENCES violations(id) ON DELETE RESTRICT,
    paid_at timestamp NOT NULL DEFAULT LOCALTIMESTAMP,
    amount numeric(10,2) NOT NULL CHECK (amount > 0),
    payment_method varchar(20) NOT NULL
        CHECK (payment_method IN ('Карта', 'Наличные', 'Банк')),
    payment_reference varchar(60)
);

-- Индексы ускоряют поиск по наиболее часто используемым внешним ключам.
CREATE INDEX idx_vehicles_owner ON vehicles(owner_id);
CREATE INDEX idx_violations_driver ON violations(driver_id);
CREATE INDEX idx_violations_vehicle ON violations(vehicle_id);
CREATE INDEX idx_violations_inspector ON violations(inspector_id);
CREATE INDEX idx_violations_date ON violations(occurred_at);
CREATE INDEX idx_payments_violation ON payments(violation_id);
CREATE INDEX idx_payments_date ON payments(paid_at);

-- Триггер запрещает сумме платежей по постановлению превышать сумму штрафа.
CREATE OR REPLACE FUNCTION prevent_fine_overpayment()
RETURNS trigger AS $$
DECLARE
    v_fine numeric(10,2);
    v_paid numeric(10,2);
BEGIN
    SELECT fine_amount
      INTO v_fine
      FROM violations
     WHERE id = NEW.violation_id
     FOR UPDATE;

    IF NOT FOUND THEN
        RAISE EXCEPTION 'Постановление с ID % не найдено', NEW.violation_id
            USING ERRCODE = '23503';
    END IF;

    SELECT COALESCE(SUM(amount), 0)
      INTO v_paid
      FROM payments
     WHERE violation_id = NEW.violation_id
       AND (TG_OP = 'INSERT' OR id <> NEW.id);

    IF v_paid + NEW.amount > v_fine THEN
        RAISE EXCEPTION 'Сумма платежей (%) превышает штраф (%)',
            v_paid + NEW.amount, v_fine
            USING ERRCODE = '23514';
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_prevent_fine_overpayment
BEFORE INSERT OR UPDATE OF violation_id, amount ON payments
FOR EACH ROW EXECUTE FUNCTION prevent_fine_overpayment();
