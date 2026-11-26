-- Deja el stock calculado desde Movimientos_Stock.
-- 1) Genera un ALTA INICIAL por producto con el saldo que falta para que
--    la suma de movimientos coincida con el stock actual.
-- 2) Crea triggers para que cualquier alta, cambio o baja de movimiento
--    recalcule el stock del producto.
-- 3) Recalcula todos los stock_actual desde los movimientos.

WITH saldos AS (
    SELECT
        p.id_producto,
        p.nombreProductos,
        COALESCE(
            p.ean_principal,
            (SELECT e.ean
             FROM EAN_Productos e
             WHERE e.id_producto = p.id_producto
               AND e.es_principal = 1
             LIMIT 1),
            ''
        ) AS ean_principal,
        p.stock_actual - COALESCE(
            (SELECT SUM(m.impacto_stock)
             FROM Movimientos_Stock m
             WHERE m.codigo_interno = p.id_producto),
            0
        ) AS saldo_inicial
    FROM Productos p
    WHERE NOT EXISTS (
        SELECT 1
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = p.id_producto
          AND m.tipo_movimiento = 'ALTA INICIAL'
    )
)
INSERT INTO Movimientos_Stock (
    fecha_hora,
    codigo_interno,
    ean_leido,
    producto,
    tipo_movimiento,
    motivo,
    cantidad,
    impacto_stock,
    usuario,
    referencia
)
SELECT
    '2026-09-01 00:00:00',
    id_producto,
    ean_principal,
    nombreProductos,
    'ALTA INICIAL',
    'SALDO INICIAL',
    saldo_inicial,
    saldo_inicial,
    'MIGRACION',
    'SALDO INICIAL DE STOCK'
FROM saldos
WHERE saldo_inicial > 0;

CREATE TRIGGER IF NOT EXISTS trg_mov_stock_insert
AFTER INSERT ON Movimientos_Stock
BEGIN
    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = NEW.codigo_interno
    )
    WHERE id_producto = NEW.codigo_interno;
END;

CREATE TRIGGER IF NOT EXISTS trg_mov_stock_update
AFTER UPDATE OF codigo_interno, impacto_stock ON Movimientos_Stock
BEGIN
    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = NEW.codigo_interno
    )
    WHERE id_producto = NEW.codigo_interno;

    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = OLD.codigo_interno
    )
    WHERE id_producto = OLD.codigo_interno;
END;

CREATE TRIGGER IF NOT EXISTS trg_mov_stock_delete
AFTER DELETE ON Movimientos_Stock
BEGIN
    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = OLD.codigo_interno
    )
    WHERE id_producto = OLD.codigo_interno;
END;

UPDATE Productos
SET stock_actual = COALESCE(
    (SELECT SUM(m.impacto_stock)
     FROM Movimientos_Stock m
     WHERE m.codigo_interno = Productos.id_producto),
    0
);
