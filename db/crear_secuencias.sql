-- Secuencia persistente para el Codigo interno de productos.
-- Evita que un producto eliminado libere su codigo y que el siguiente
-- producto vuelva a usar el mismo Codigo interno.
--
-- Es idempotente: se puede ejecutar mas de una vez.

CREATE TABLE IF NOT EXISTS Secuencias (
    nombre TEXT PRIMARY KEY,
    valor INTEGER NOT NULL
);

-- Toma el mayor codigo existente en la tabla de productos.
INSERT OR IGNORE INTO Secuencias (nombre, valor)
SELECT 'producto', COALESCE(MAX(id_producto), 0)
FROM Productos;

-- Se asegura de no quedar por debajo de ningun codigo presente en el historial.
UPDATE Secuencias
SET valor = MAX(
    valor,
    COALESCE((SELECT MAX(codigo_interno) FROM Movimientos_Stock), 0),
    COALESCE((SELECT MAX(CAST(codigo_interno AS INTEGER)) FROM Detalle_Ventas), 0),
    COALESCE((SELECT MAX(codigo_interno) FROM Correccion_Stock), 0)
)
WHERE nombre = 'producto';
