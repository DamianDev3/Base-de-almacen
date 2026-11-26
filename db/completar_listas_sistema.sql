-- Completa las listas controladas del sistema con los valores del Excel.
ALTER TABLE lista_sistema ADD COLUMN si_no TEXT;

UPDATE lista_sistema
SET
    rol_del_sistema = 'ADMINISTRADOR,LOGISTICA,VENDEDOR',
    revision_precio = 'REVISAR,OK,MAL',
    estado_compra = 'PENDIENTE,COMPRADO,OMITIDO',
    direccion_stock = 'SUMA,RESTA',
    tipo_movimiento = 'INGRESO,VENTA,CORRECCIÓN,ALTA INICIAL,ANULACIÓN VENTA',
    motivo_correccion = 'ROTURA,VENCIMIENTO,CONSUMO INTERNO,DIFERENCIA DE INVENTARIO,ERROR DE CARGA,PÉRDIDA / ROBO,OTRO',
    medio_de_pago = 'EFECTIVO,TRANSFERENCIA,DEBITO,CREDITO,QR',
    estado_de_venta = 'CONFIRMADA,ANULADA',
    si_no = 'SI,NO',
    unidad_de_medicion = 'UNIDAD,G,KG,ML,L';
