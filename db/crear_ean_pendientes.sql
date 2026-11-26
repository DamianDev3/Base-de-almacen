-- Bandeja de EAN desconocidos.
-- Un EAN que no existe en la base se guarda aca para que un Administrador
-- complete el alta del producto o lo vincule a un producto existente.
--
-- Es idempotente: se puede ejecutar mas de una vez.

CREATE TABLE IF NOT EXISTS EAN_Pendientes (
    id_pendiente INTEGER PRIMARY KEY AUTOINCREMENT,
    ean TEXT NOT NULL UNIQUE,
    fecha_hora TEXT NOT NULL,
    usuario TEXT,
    origen TEXT,
    estado TEXT NOT NULL DEFAULT 'PENDIENTE',
    id_producto INTEGER,
    fecha_hora_proceso TEXT,
    usuario_proceso TEXT,
    observacion TEXT
);

CREATE INDEX IF NOT EXISTS idx_ean_pendientes_estado
    ON EAN_Pendientes(estado);
