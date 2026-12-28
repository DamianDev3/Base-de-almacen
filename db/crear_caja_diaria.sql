-- Tabla de cierre/apertura de caja diaria.
-- Basada en la clase CajaDiaria.

CREATE TABLE IF NOT EXISTS Caja_Diaria (
    id_caja INTEGER PRIMARY KEY AUTOINCREMENT,
    responsable TEXT NOT NULL,
    fecha_apertura TEXT NOT NULL,
    fecha_cierre TEXT,
    estado_caja INTEGER NOT NULL DEFAULT 1 CHECK (estado_caja IN (0, 1)),
    saldo_inicial REAL NOT NULL DEFAULT 0.0,
    recaudacion_dia REAL NOT NULL DEFAULT 0.0,
    motivo TEXT NOT NULL DEFAULT 'Sin_motivo'
);

CREATE INDEX IF NOT EXISTS idx_caja_diaria_estado
    ON Caja_Diaria(estado_caja);
