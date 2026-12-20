BEGIN;

TRUNCATE TABLE
    payments,
    violations,
    vehicles,
    persons,
    inspectors,
    departments,
    violation_types,
    vehicle_categories
RESTART IDENTITY CASCADE;

\ir data.sql

COMMIT;
