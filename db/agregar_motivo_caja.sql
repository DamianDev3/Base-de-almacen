-- Agrega la columna motivo a la tabla Caja_Diaria existente.
-- Ejecutar una sola vez sobre bases creadas antes del 2026-12-17.

ALTER TABLE Caja_Diaria
    ADD COLUMN motivo TEXT NOT NULL DEFAULT 'Sin_motivo';
