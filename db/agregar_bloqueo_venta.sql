-- Bloqueo de venta cuando el stock llega a 0.
-- El producto se desbloquea recién cuando el stock alcanza el stock objetivo.
ALTER TABLE Productos ADD COLUMN bloqueado_venta INTEGER NOT NULL DEFAULT 0;

UPDATE Productos
SET bloqueado_venta = CASE WHEN stock_actual <= 0 THEN 1 ELSE 0 END;

DROP TRIGGER IF EXISTS trg_mov_stock_insert;
DROP TRIGGER IF EXISTS trg_mov_stock_update;
DROP TRIGGER IF EXISTS trg_mov_stock_delete;

CREATE TRIGGER trg_mov_stock_insert
AFTER INSERT ON Movimientos_Stock
BEGIN
    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = NEW.codigo_interno
    )
    WHERE id_producto = NEW.codigo_interno;

    UPDATE Productos
    SET bloqueado_venta = CASE
        WHEN stock_actual <= 0 THEN 1
        WHEN stock_actual >= stock_objetivo THEN 0
        ELSE bloqueado_venta
    END
    WHERE id_producto = NEW.codigo_interno;
END;

CREATE TRIGGER trg_mov_stock_update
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
    SET bloqueado_venta = CASE
        WHEN stock_actual <= 0 THEN 1
        WHEN stock_actual >= stock_objetivo THEN 0
        ELSE bloqueado_venta
    END
    WHERE id_producto = NEW.codigo_interno;

    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = OLD.codigo_interno
    )
    WHERE id_producto = OLD.codigo_interno;

    UPDATE Productos
    SET bloqueado_venta = CASE
        WHEN stock_actual <= 0 THEN 1
        WHEN stock_actual >= stock_objetivo THEN 0
        ELSE bloqueado_venta
    END
    WHERE id_producto = OLD.codigo_interno;
END;

CREATE TRIGGER trg_mov_stock_delete
AFTER DELETE ON Movimientos_Stock
BEGIN
    UPDATE Productos
    SET stock_actual = (
        SELECT COALESCE(SUM(m.impacto_stock), 0)
        FROM Movimientos_Stock m
        WHERE m.codigo_interno = OLD.codigo_interno
    )
    WHERE id_producto = OLD.codigo_interno;

    UPDATE Productos
    SET bloqueado_venta = CASE
        WHEN stock_actual <= 0 THEN 1
        WHEN stock_actual >= stock_objetivo THEN 0
        ELSE bloqueado_venta
    END
    WHERE id_producto = OLD.codigo_interno;
END;
