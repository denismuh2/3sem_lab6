-- Скрипт запускается через psql из Makefile.
SELECT 'CREATE DATABASE laba6_gibdd'
WHERE NOT EXISTS (SELECT 1 FROM pg_database WHERE datname = 'laba6_gibdd')
\gexec
\connect laba6_gibdd

BEGIN;
SELECT to_regclass('public.violations') IS NOT NULL AS ready
\gset
\if :ready
    \echo 'База уже содержит таблицы. Существующие данные сохранены.'
\else
    \ir schema.sql
    \ir data.sql
    \echo 'Структура создана, демонстрационные данные загружены.'
\endif
COMMIT;
