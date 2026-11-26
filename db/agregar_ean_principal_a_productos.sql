-- Agrega el EAN principal directamente en la tabla Productos.
-- La fuente de verdad sigue siendo EAN_Productos; esta columna se mantiene
-- sincronizada con triggers para que se pueda consultar en la tabla de productos.
ALTER TABLE Productos ADD COLUMN ean_principal TEXT;

-- Poblar los productos existentes con su EAN principal.
UPDATE Productos
SET ean_principal = (
    SELECT e.ean
    FROM EAN_Productos e
    WHERE e.id_producto = Productos.id_producto
      AND e.es_principal = 1
    LIMIT 1
);

-- Mantener la columna cuando se inserta un EAN principal.
CREATE TRIGGER IF NOT EXISTS trg_producto_ean_principal_insert
AFTER INSERT ON EAN_Productos
WHEN NEW.es_principal = 1
BEGIN
    UPDATE Productos
    SET ean_principal = NEW.ean
    WHERE id_producto = NEW.id_producto;
END;

-- Mantener la columna cuando cambia el EAN, el producto o el estado principal.
CREATE TRIGGER IF NOT EXISTS trg_producto_ean_principal_update
AFTER UPDATE OF ean, es_principal, id_producto ON EAN_Productos
BEGIN
    UPDATE Productos
    SET ean_principal = (
        SELECT e.ean
        FROM EAN_Productos e
        WHERE e.id_producto = NEW.id_producto
          AND e.es_principal = 1
        LIMIT 1
    )
    WHERE id_producto = NEW.id_producto;

    UPDATE Productos
    SET ean_principal = (
        SELECT e.ean
        FROM EAN_Productos e
        WHERE e.id_producto = OLD.id_producto
          AND e.es_principal = 1
        LIMIT 1
    )
    WHERE id_producto = OLD.id_producto;
END;

-- Mantener la columna si se elimina un EAN.
CREATE TRIGGER IF NOT EXISTS trg_producto_ean_principal_delete
AFTER DELETE ON EAN_Productos
BEGIN
    UPDATE Productos
    SET ean_principal = (
        SELECT e.ean
        FROM EAN_Productos e
        WHERE e.id_producto = OLD.id_producto
          AND e.es_principal = 1
        LIMIT 1
    )
    WHERE id_producto = OLD.id_producto;
END;
