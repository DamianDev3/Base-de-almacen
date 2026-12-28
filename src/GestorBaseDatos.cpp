#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../include/GestorBaseDatos.h"
#include "../include/Productos.h"
#include "../include/EanProductos.h"
#include "../include/subCategoria.h"
#include "../include/Categorias.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Ventas.h"
#include "../include/DetalleVenta.h"
#include "../include/PagosVenta.h"
#include "../include/CorreccionStock.h"
#include "../include/MovimientoStock.h"
#include "../include/Comparador.h"
#include "../include/ListasDeSistema.h"
#include "../include/Selector.h"
#include "../include/Consola.h"
#include "../include/Entrada.h"
#include "../include/Formato.h"
#include "../include/FechayHora.h"
#include "../include/Menus.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>
#include <cstring> 
#include "../lib/sqlite_orm/sqlite_orm.h"

using namespace std;
using namespace sqlite_orm;
namespace
{
    
    vector<string> separarLista(const string& valores)
    {
        vector<string> resultado;
        string actual = "";

        for (size_t i = 0; i <= valores.size(); i++)
        {
            if (i == valores.size() || valores[i] == ',')
            {
                size_t inicio = actual.find_first_not_of(" \t");
                if (inicio != string::npos)
                {
                    size_t fin = actual.find_last_not_of(" \t");
                    resultado.push_back(actual.substr(inicio, fin - inicio + 1));
                }
                actual = "";
            }
            else
            {
                actual += valores[i];
            }
        }

        return resultado;
    }

    MovimientoStock armarMovimiento(const string& fechaHora,
                                    const Productos& producto,
                                    const string& ean,
                                    const string& tipoMovimiento,
                                    const string& motivo,
                                    int cantidad,
                                    int impactoStock,
                                    const string& usuario,
                                    const string& referencia)
    {
        MovimientoStock movimiento;
        movimiento.setIdMovimiento(0);
        movimiento.setFechaHora(fechaHora);
        movimiento.setCodigoInterno(producto.getIdProducto());
        movimiento.setEanLeido(ean);
        movimiento.setProducto(producto.getNombreProducto());
        movimiento.setTipoMovimiento(tipoMovimiento);
        movimiento.setMotivo(motivo);
        movimiento.setCantidad(cantidad);
        movimiento.setImpactoStock(impactoStock);
        movimiento.setUsuario(usuario);
        movimiento.setReferencia(referencia);
        return movimiento;
    }

    string fechaHoraActual()
    {
        FechayHora ahora;
        ahora.actualizarAhora();
        return ahora.getFechaHoraSQL();
    }

    /// El stock negativo ya no bloquea la venta: el producto queda marcado
    /// para que Administracion o Logistica revisen el stock.
    bool productoRequiereRevisionStock(const Productos& producto)
    {
        return producto.getRevisarStock() || producto.getStockActual() < 0;
    }

    /// El precio de venta solo lo ven Administracion y Vendedores.
    /// Logistica puede operar con stock sin ver importes.
    bool usuarioPuedeVerPrecios()
    {
        ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
        const string rol = usuarioActual.getRolUsuario();
        return rol == "ADMINISTRADOR" || rol == "VENDEDOR";
    }

    /// Oculta importes embebidos en textos historicos, por ejemplo
    /// "COMPRA HOY - Proveedor - $1234.00 - REVISAR".
    string referenciaSinImportes(const string& referencia)
    {
        size_t posicion = referencia.find('$');
        if (posicion == string::npos)
        {
            return referencia;
        }
        return referencia.substr(0, posicion) + "$ (oculto)";
    }

    struct CategoriaORM
    {
        int id;
        string nombre;
    };

    struct SubcategoriaORM
    {
        int id;
        string nombre;
        int idCategoria;
    };

    struct VentaORM
    {
        int idVenta = 0;
        string fechaHora;
        string vendedor;
        double totalVenta = 0;
        double totalPagado = 0;
        double diferenciaPago = 0;
        string estadoVenta;
        string tipoMovimiento;
        string anuladaPor;
        string fechaHoraAnulacion;
        string motivoAnulacion;
        string observacion;
    };

    struct CajaDiariaORM
    {
        int idCaja = 0;
        string responsable;
        string fechaApertura;
        string fechaCierre;
        bool estadoCaja = false;
        double saldoInicial = 0.0;
        double recaudacionDia = 0.0;
        string motivo;
    };

    struct SecuenciaORM
    {
        string nombre;
        int valor = 0;
    };

    struct EanPendienteORM
    {
        int idPendiente = 0;
        string ean;
        string fechaHora;
        string usuario;
        string origen;
        string estado;
        int idProducto = 0;
        string fechaHoraProceso;
        string usuarioProceso;
        string observacion;
    };

    bool existeArchivo(const string& ruta)
    {
        DWORD atributos = GetFileAttributesA(ruta.c_str());
        return atributos != INVALID_FILE_ATTRIBUTES &&
               (atributos & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    string directorioEjecutable()
    {
        char ruta[MAX_PATH] = {0};
        DWORD largo = GetModuleFileNameA(nullptr, ruta, MAX_PATH);

        if (largo == 0 || largo >= MAX_PATH)
        {
            return "";
        }

        string completa(ruta, largo);
        size_t posicion = completa.find_last_of("\\/");
        if (posicion == string::npos)
        {
            return "";
        }

        return completa.substr(0, posicion);
    }

    string rutaBaseDatos()
    {
        const string relativa = "db/Almacen.db";

        // Primero respeta la carpeta desde donde se ejecuta.
        if (existeArchivo(relativa))
        {
            return relativa;
        }

        // Si no esta ahi, busca junto al ejecutable y en sus carpetas padre.
        const string directorio = directorioEjecutable();
        if (!directorio.empty())
        {
            const string candidatos[] = {
                directorio + "\\db\\Almacen.db",
                directorio + "\\..\\db\\Almacen.db",
                directorio + "\\..\\..\\db\\Almacen.db"
            };

            for (const auto& candidato : candidatos)
            {
                if (existeArchivo(candidato))
                {
                    return candidato;
                }
            }
        }

        return relativa;
    }

    auto crearStorageAlmacen()
    {
        static const string ruta = rutaBaseDatos();
        return make_storage(ruta,
            make_table("Productos",
                make_column("id_producto", &Productos::getIdProducto, &Productos::setIdProducto, primary_key()),
                make_column("nombreProductos", &Productos::getNombreProducto, &Productos::setNombreProducto),
                make_column("MarcaProductos", &Productos::getMarcaProducto, &Productos::setMarcaProducto),
                make_column("variantes", &Productos::getVariantes, &Productos::setVariantes),
                make_column("caracteristicas", &Productos::getCaracteristicas, &Productos::setCaracteristicas),
                make_column("envase", &Productos::getEnvase, &Productos::setEnvase),
                make_column("contenido", &Productos::getContenido, &Productos::setContenido),
                make_column("unidad", &Productos::getUnidad, &Productos::setUnidad),
                make_column("unidades_pack", &Productos::getUnidades, &Productos::setUnidades),
                make_column("precio_venta", &Productos::getPrecio, &Productos::setPrecio),
                make_column("stock_minimo", &Productos::getStockMinimo, &Productos::setStockMinimo),
                make_column("stock_objetivo", &Productos::getStockObjetivo, &Productos::setStockObjetivo),
                make_column("stock_actual", &Productos::getStockActual, &Productos::setStockActual),
                make_column("id_subcategoria", &Productos::getIdSubcategoria, &Productos::setIdSubcategoria),
                make_column("observacion", &Productos::getObservacion, &Productos::setObservacion),
                make_column("bloqueado_venta", &Productos::getBloqueadoVenta, &Productos::setBloqueadoVenta),
                make_column("revisar_stock", &Productos::getRevisarStock, &Productos::setRevisarStock)),
            make_table("Caja_Diaria",
                make_column("id_caja", &CajaDiariaORM::idCaja, primary_key(), autoincrement()),
                make_column("responsable", &CajaDiariaORM::responsable),
                make_column("fecha_apertura", &CajaDiariaORM::fechaApertura),
                make_column("fecha_cierre", &CajaDiariaORM::fechaCierre),
                make_column("estado_caja", &CajaDiariaORM::estadoCaja),
                make_column("saldo_inicial", &CajaDiariaORM::saldoInicial),
                make_column("recaudacion_dia", &CajaDiariaORM::recaudacionDia),
                make_column("motivo", &CajaDiariaORM::motivo)),
            make_table("Secuencias",
                make_column("nombre", &SecuenciaORM::nombre, primary_key()),
                make_column("valor", &SecuenciaORM::valor)),
            make_table("EAN_Productos",
                make_column("id_ean", &EanProductos::getIdEanProduct, &EanProductos::setIdEanProduct, primary_key(), autoincrement()),
                make_column("ean", &EanProductos::getEanProductos, &EanProductos::setEanProductos, unique()),
                make_column("id_producto", &EanProductos::getIdProductoorigen, &EanProductos::setIdProductoorigen),
                make_column("es_principal", &EanProductos::getEanEsPrincipal, &EanProductos::setEanEsPrincipal),
                make_column("es_adicional", &EanProductos::getEanEsAdicional, &EanProductos::setEanEsAdicional)),
            make_table("EAN_Pendientes",
                make_column("id_pendiente", &EanPendienteORM::idPendiente, primary_key(), autoincrement()),
                make_column("ean", &EanPendienteORM::ean, unique()),
                make_column("fecha_hora", &EanPendienteORM::fechaHora),
                make_column("usuario", &EanPendienteORM::usuario),
                make_column("origen", &EanPendienteORM::origen),
                make_column("estado", &EanPendienteORM::estado),
                make_column("id_producto", &EanPendienteORM::idProducto),
                make_column("fecha_hora_proceso", &EanPendienteORM::fechaHoraProceso),
                make_column("usuario_proceso", &EanPendienteORM::usuarioProceso),
                make_column("observacion", &EanPendienteORM::observacion)),
            make_table("Categorias",
                make_column("id", &CategoriaORM::id, primary_key(), autoincrement()),
                make_column("nombre_categorias", &CategoriaORM::nombre)),
            make_table("Subcategorias",
                make_column("id", &SubcategoriaORM::id, primary_key(), autoincrement()),
                make_column("nombre_subcategorias", &SubcategoriaORM::nombre),
                make_column("id_categoria", &SubcategoriaORM::idCategoria)),
            make_table("Usuarios",
                make_column("id_usuarios", &ClaseUsuarios::getIdUsuario, &ClaseUsuarios::setIdUsuario, primary_key(), autoincrement()),
                make_column("Nombre_usuario", &ClaseUsuarios::getNombreUsuario, &ClaseUsuarios::setNombreUsuario, unique()),
                make_column("Apellido_usuario", &ClaseUsuarios::getApellidoUsuario, &ClaseUsuarios::setApellidoUsuario),
                make_column("Password_usuario", &ClaseUsuarios::getPassword, &ClaseUsuarios::setPassword),
                make_column("Rol_usuario", &ClaseUsuarios::getRolUsuario, &ClaseUsuarios::setRolUsuario)),
            make_table("Ventas",
                make_column("id_venta", &VentaORM::idVenta, primary_key(), autoincrement()),
                make_column("fecha_hora", &VentaORM::fechaHora),
                make_column("vendedor", &VentaORM::vendedor),
                make_column("total_venta", &VentaORM::totalVenta),
                make_column("total_pagado", &VentaORM::totalPagado),
                make_column("diferencia_pago", &VentaORM::diferenciaPago),
                make_column("estado_venta", &VentaORM::estadoVenta),
                make_column("tipo_movimiento", &VentaORM::tipoMovimiento),
                make_column("anulada_por", &VentaORM::anuladaPor),
                make_column("fecha_hora_anulacion", &VentaORM::fechaHoraAnulacion),
                make_column("motivo_anulacion", &VentaORM::motivoAnulacion),
                make_column("observacion", &VentaORM::observacion)),
            make_table("Detalle_Ventas",
                make_column("id_detalle", &DetalleVenta::getIdDetalle, &DetalleVenta::setIdDetalle, primary_key(), autoincrement()),
                make_column("id_venta", &DetalleVenta::getIdVenta, &DetalleVenta::setIdVenta),
                make_column("codigo_interno", &DetalleVenta::getCodigoInterno, &DetalleVenta::setCodigoInterno),
                make_column("ean_detectado", &DetalleVenta::getEanD, &DetalleVenta::setEanD),
                make_column("producto", &DetalleVenta::getProductoSnapshot, &DetalleVenta::setProductoSnapshot),
                make_column("precio", &DetalleVenta::getPrecio, &DetalleVenta::setPrecio),
                make_column("cantidad", &DetalleVenta::getCantidadP, &DetalleVenta::setCantidadP),
                make_column("subtotal", &DetalleVenta::getSubTotal, &DetalleVenta::setSubTotal)),
            make_table("Pagos_Venta",
                make_column("id_pago", &PagosVenta::getIdPago, &PagosVenta::setIdPago, primary_key(), autoincrement()),
                make_column("id_venta", &PagosVenta::getIdVTA, &PagosVenta::setIdVTA),
                make_column("medio_pago", &PagosVenta::getMediodePago, &PagosVenta::setMediodePago),
                make_column("importe", &PagosVenta::getSubtotal, &PagosVenta::setSubtotal)),
            make_table("lista_sistema",
                make_column("rol_del_sistema", &ListasDeSistema::getRolsistema, &ListasDeSistema::setRoldeSistema),
                make_column("revision_precio", &ListasDeSistema::getRevisionPrecio, &ListasDeSistema::setRevicionPrecio),
                make_column("estado_compra", &ListasDeSistema::getEstadoCompra, &ListasDeSistema::setEstadoCompra),
                make_column("direccion_stock", &ListasDeSistema::getDireccionstock, &ListasDeSistema::setDirecionstock),
                make_column("tipo_movimiento", &ListasDeSistema::getTipoMovimiento, &ListasDeSistema::settipoMovimiento),
                make_column("motivo_correccion", &ListasDeSistema::getmotivoCorreccion, &ListasDeSistema::setmotivoCorreccion),
                make_column("medio_de_pago", &ListasDeSistema::getMediodePago, &ListasDeSistema::setMediodePago),
                make_column("estado_de_venta", &ListasDeSistema::getEstadoVenta, &ListasDeSistema::setEstadodeVenta),
                make_column("unidad_de_medicion", &ListasDeSistema::getUnidadMedicon, &ListasDeSistema::setUnidadMedicion),
                make_column("si_no", &ListasDeSistema::getSiNo, &ListasDeSistema::setSiNo)),
            make_table("Correccion_Stock",
                make_column("id_correccion", &CorreccionStock::getIdCorreccion, &CorreccionStock::setIdCorreccion, primary_key(), autoincrement()),
                make_column("fecha_hora", &CorreccionStock::getFechayHoracorreccion, &CorreccionStock::setFehcayHora),
                make_column("codigo_interno", &CorreccionStock::getCodigoInterno, &CorreccionStock::setCodigoInterno),
                make_column("ean_leido", &CorreccionStock::getProductoEan, &CorreccionStock::setProductoEan),
                make_column("producto", &CorreccionStock::getProductoCorregido, &CorreccionStock::setProductoCorregido),
                make_column("stock_actual", &CorreccionStock::getStockactual, &CorreccionStock::setStockActual),
                make_column("motivo", &CorreccionStock::getListaSistema, &CorreccionStock::setListaDeSistemas),
                make_column("cantidad", &CorreccionStock::getCatnidadcorregida, &CorreccionStock::setCantidadCorregida),
                make_column("direccion", &CorreccionStock::getDireccion, &CorreccionStock::setDireccion),
                make_column("stock_resultante", &CorreccionStock::getStockResultante, &CorreccionStock::setStockResultante),
                make_column("usuario", &CorreccionStock::getUsuarioCorreccion, &CorreccionStock::setUsuarioCorreccion),
                make_column("id_movimiento", &CorreccionStock::getIdMovimiento, &CorreccionStock::setIdMovimiento)),
            make_table("Movimientos_Stock",
                make_column("id_movimiento", &MovimientoStock::getIdMovimiento, &MovimientoStock::setIdMovimiento, primary_key(), autoincrement()),
                make_column("fecha_hora", &MovimientoStock::getFechaHora, &MovimientoStock::setFechaHora),
                make_column("codigo_interno", &MovimientoStock::getCodigoInterno, &MovimientoStock::setCodigoInterno),
                make_column("ean_leido", &MovimientoStock::getEanLeido, &MovimientoStock::setEanLeido),
                make_column("producto", &MovimientoStock::getProducto, &MovimientoStock::setProducto),
                make_column("tipo_movimiento", &MovimientoStock::getTipoMovimiento, &MovimientoStock::setTipoMovimiento),
                make_column("motivo", &MovimientoStock::getMotivo, &MovimientoStock::setMotivo),
                make_column("cantidad", &MovimientoStock::getCantidad, &MovimientoStock::setCantidad),
                make_column("impacto_stock", &MovimientoStock::getImpactoStock, &MovimientoStock::setImpactoStock),
                make_column("usuario", &MovimientoStock::getUsuario, &MovimientoStock::setUsuario),
                make_column("referencia", &MovimientoStock::getReferencia, &MovimientoStock::setReferencia)),
            make_table("Comparador",
                make_column("Código / EAN SEPA", &Comparador::getCodigoEanSepa, &Comparador::setCodigoEanSepa),
                make_column("Producto", &Comparador::getProducto, &Comparador::setProducto),
                make_column("Marca", &Comparador::getMarca, &Comparador::setMarca),
                make_column("Makro Benavídez", &Comparador::getMakroBenavidez, &Comparador::setMakroBenavidez),
                make_column("Yaguar Maschwitz", &Comparador::getYaguarMaschwitz, &Comparador::setYaguarMaschwitz),
                make_column("Maxiconsumo Pacheco", &Comparador::getMaxiconsumoPacheco, &Comparador::setMaxiconsumoPacheco),
                make_column("Vital El Talar", &Comparador::getVitalElTalar, &Comparador::setVitalElTalar),
                make_column("Mejor precio", &Comparador::getMejorPrecio, &Comparador::setMejorPrecio),
                make_column("Mayorista más barato", &Comparador::getMayoristaMasBarato, &Comparador::setMayoristaMasBarato),
                make_column("Cant. precios", &Comparador::getCantPrecios, &Comparador::setCantPrecios),
                make_column("Diferencia máx.-mín.", &Comparador::getDiferenciaMaxMin, &Comparador::setDiferenciaMaxMin),
                make_column("Ahorro máximo %", &Comparador::getAhorroMaximo, &Comparador::setAhorroMaximo)));
    }

    /// Devuelve el EAN principal de un producto ("" si no tiene).
    string eanPrincipalDeProducto(int idProducto)
    {
        auto storage = crearStorageAlmacen();

        auto eans = storage.get_all<EanProductos>(
            where(c(&EanProductos::getIdProductoorigen) == idProducto));

        for (auto &e : eans)
        {
            if (e.getEanEsPrincipal())
            {
                return e.getEanProductos();
            }
        }

        return "";
    }
}

GestorBaseDatos::GestorBaseDatos() {
    _db = nullptr;
}

GestorBaseDatos::~GestorBaseDatos() {
    desconectar();
}

bool GestorBaseDatos::conectar(const char* nombreArchivo) {
    int res = sqlite3_open(nombreArchivo, &_db);
    return (res == SQLITE_OK);
}

void GestorBaseDatos::desconectar() {
    if (_db != nullptr) {
        sqlite3_close(_db);
        _db = nullptr;
    }
}

void GestorBaseDatos::AlmacenInventario()
{
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    map<int, string> eanPrincipalPorProducto;
    auto eanesPrincipales = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanEsPrincipal) == true));
    for (auto& ean : eanesPrincipales)
    {
        eanPrincipalPorProducto[ean.getIdProductoorigen()] = ean.getEanProductos();
    }

    auto categorias = storage.get_all<CategoriaORM>(order_by(&CategoriaORM::id));
    map<int, string> nombreCategoria;
    for (auto& cat : categorias)
    {
        nombreCategoria[cat.id] = cat.nombre;
    }

    auto subcategorias = storage.get_all<SubcategoriaORM>(order_by(&SubcategoriaORM::id));
    map<int, pair<string, int>> datosSubcategoria;
    for (auto& sub : subcategorias)
    {
        datosSubcategoria[sub.id] = make_pair(sub.nombre, sub.idCategoria);
    }

    struct FilaInventario
    {
        Productos producto;
        int idCategoria;
        int idSubcategoria;
        string categoria;
        string subcategoria;
        string eanPrincipal;
    };

    auto productos = storage.get_all<Productos>(order_by(&Productos::getNombreProducto));
    vector<FilaInventario> inventario;

    for (auto& producto : productos)
    {
        FilaInventario fila;
        fila.producto = producto;
        fila.idCategoria = 0;
        fila.idSubcategoria = producto.getIdSubcategoria();
        fila.categoria = "SIN CATEGORIA";
        fila.subcategoria = "SIN SUBCATEGORIA";

        auto subcategoriaEncontrada = datosSubcategoria.find(producto.getIdSubcategoria());
        if (subcategoriaEncontrada != datosSubcategoria.end())
        {
            fila.idCategoria = subcategoriaEncontrada->second.second;
            fila.subcategoria = subcategoriaEncontrada->second.first;

            auto categoriaEncontrada = nombreCategoria.find(fila.idCategoria);
            if (categoriaEncontrada != nombreCategoria.end())
            {
                fila.categoria = categoriaEncontrada->second;
            }
        }

        auto eanEncontrado = eanPrincipalPorProducto.find(producto.getIdProducto());
        if (eanEncontrado != eanPrincipalPorProducto.end())
        {
            fila.eanPrincipal = eanEncontrado->second;
        }

        inventario.push_back(fila);
    }

    std::sort(inventario.begin(), inventario.end(),
        [](const FilaInventario& a, const FilaInventario& b)
        {
            if (a.idCategoria != b.idCategoria)
            {
                return a.idCategoria < b.idCategoria;
            }
            if (a.idSubcategoria != b.idSubcategoria)
            {
                return a.idSubcategoria < b.idSubcategoria;
            }
            return a.producto.getNombreProducto() < b.producto.getNombreProducto();
        });

    const bool hayProductosParaRevisar = std::any_of(
        inventario.begin(), inventario.end(),
        [](const FilaInventario& fila)
        {
            return productoRequiereRevisionStock(fila.producto);
        });

    auto textoCampo = [](const string& valor, const string& porDefecto)
    {
        return valor.empty() ? porDefecto : valor;
    };

    struct ColumnaTabla
    {
        const char* titulo;
        int deseado;
        int minimo;
    };

    const vector<ColumnaTabla> columnas = {
        {"CODIGO / ID", 12, 11},
        {"EAN", 14, 8},
        {"CATEGORIA", 18, 6},
        {"SUBCATEG.", 20, 6},
        {"PRODUCTO", 30, 10},
        {"MARCA", 14, 5},
        {"VARIANTE", 10, 4},
        {"CARACT.", 14, 6},
        {"ENVASE", 10, 4},
        {"CONTENIDO", 10, 4},
        {"UNIDAD", 6, 4},
        {"PACK", 4, 3},
        {"PRECIO", 10, 7},
        {"MIN", 4, 3},
        {"OBJ", 4, 3},
        {"ACTUAL", 6, 4},
        {"OBSERV.", 14, 5}
    };

    const int espaciosCodigoEan = 3;

    vector<int> anchos;

    auto ajustarColumna = [](const string& valor, int ancho)
    {
        string texto = Consola::recortar(valor, ancho);
        int visible = Consola::largoVisible(texto);
        if (visible < ancho)
        {
            texto.append(ancho - visible, ' ');
        }
        return texto;
    };

    auto construirFila = [&](const vector<string>& valores)
    {
        string fila;
        for (size_t i = 0; i < anchos.size(); i++)
        {
            if (i > 0)
            {
                if (i == 1)
                {
                    fila.append(espaciosCodigoEan, ' ');
                }
                else
                {
                    fila += " ";
                }
            }
            fila += ajustarColumna(valores[i], anchos[i]);
        }
        return fila;
    };

    string separador;
    string lineaTitulos;
    int filasPorPagina = 1;

    string filtroTexto;
    int filtroCategoria = 0;
    int filtroSubcategoria = 0;
    int paginaActual = 0;

    auto minusculas = [](string texto)
    {
        for (char& caracter : texto)
        {
            caracter = static_cast<char>(std::tolower(static_cast<unsigned char>(caracter)));
        }
        return texto;
    };

    auto aplicarFiltro = [&]()
    {
        vector<const FilaInventario*> visibles;
        string buscado = minusculas(filtroTexto);

        for (const auto& fila : inventario)
        {
            if (filtroCategoria != 0 && fila.idCategoria != filtroCategoria)
            {
                continue;
            }
            if (filtroSubcategoria != 0 && fila.idSubcategoria != filtroSubcategoria)
            {
                continue;
            }
            if (!buscado.empty())
            {
                string datos = to_string(fila.producto.getIdProducto()) + " " +
                                    fila.eanPrincipal + " " +
                                    fila.producto.getNombreProducto() + " " +
                                    fila.producto.getMarcaProducto() + " " +
                                    fila.categoria + " " + fila.subcategoria;
                if (minusculas(datos).find(buscado) == string::npos)
                {
                    continue;
                }
            }
            visibles.push_back(&fila);
        }

        return visibles;
    };

    int notasInventario = 0;
    if (!verPrecios)
    {
        notasInventario++;
    }
    if (hayProductosParaRevisar)
    {
        notasInventario++;
    }

    auto recalcularTabla = [&]()
    {
        anchos.clear();
        int anchoTabla = 0;

        for (const auto& columna : columnas)
        {
            anchos.push_back(columna.deseado);
            anchoTabla += columna.deseado;
        }

        anchoTabla += static_cast<int>(columnas.size()) - 1;
        if (columnas.size() > 1)
        {
            anchoTabla += espaciosCodigoEan - 1;
        }

        const int anchoDisponible = std::max(40, Consola::ancho() - 2);
        while (anchoTabla > anchoDisponible)
        {
            int indice = -1;
            int mayorMargen = 0;
            for (size_t i = 0; i < anchos.size(); i++)
            {
                int margen = anchos[i] - columnas[i].minimo;
                if (margen > mayorMargen)
                {
                    mayorMargen = margen;
                    indice = static_cast<int>(i);
                }
            }
            if (indice < 0)
            {
                break;
            }
            anchos[indice]--;
            anchoTabla--;
        }

        separador.assign(anchoTabla, '-');

        vector<string> titulos;
        for (const auto& columna : columnas)
        {
            titulos.push_back(columna.titulo);
        }
        lineaTitulos = construirFila(titulos);

        filasPorPagina = std::max(
            1,
            Consola::alto() - 11 - notasInventario);
    };

    recalcularTabla();

    while (true)
    {
        vector<const FilaInventario*> visibles = aplicarFiltro();
        int totalRegistros = static_cast<int>(visibles.size());
        int totalPaginas = std::max(1, (totalRegistros + filasPorPagina - 1) / filasPorPagina);

        if (paginaActual >= totalPaginas)
        {
            paginaActual = totalPaginas - 1;
        }
        if (paginaActual < 0)
        {
            paginaActual = 0;
        }

        vector<string> partesFiltro;
        if (!filtroTexto.empty())
        {
            partesFiltro.push_back("Texto: " + filtroTexto);
        }
        if (filtroCategoria != 0)
        {
            auto categoria = nombreCategoria.find(filtroCategoria);
            if (categoria != nombreCategoria.end())
            {
                partesFiltro.push_back("Categoria: " + categoria->second);
            }
        }
        if (filtroSubcategoria != 0)
        {
            auto subcategoria = datosSubcategoria.find(filtroSubcategoria);
            if (subcategoria != datosSubcategoria.end())
            {
                partesFiltro.push_back("Subcategoria: " + subcategoria->second.first);
            }
        }

        string filtroInfo = "Sin filtro";
        if (!partesFiltro.empty())
        {
            filtroInfo.clear();
            for (size_t i = 0; i < partesFiltro.size(); i++)
            {
                if (i > 0)
                {
                    filtroInfo += " | ";
                }
                filtroInfo += partesFiltro[i];
            }
        }

        Consola::pantallaTitulo(
            "BASE DE ALMACEN - PRODUCTOS",
            "Pagina " + to_string(paginaActual + 1) + " de " + to_string(totalPaginas) +
            " | Productos: " + to_string(totalRegistros) + " | " + filtroInfo);
        cout << separador << endl;
        cout << lineaTitulos << endl;
        cout << separador << endl;

        int inicio = paginaActual * filasPorPagina;
        int fin = std::min(inicio + filasPorPagina, totalRegistros);

        if (visibles.empty())
        {
            cout << "No hay productos que coincidan con el filtro." << endl;
        }
        else
        {
            for (int i = inicio; i < fin; i++)
            {
                const FilaInventario& fila = *visibles[i];
                const Productos& producto = fila.producto;
                int unidadesPack = producto.getUnidades() > 0 ? producto.getUnidades() : 1;

                string nombreProducto = producto.getNombreProducto();
                if (productoRequiereRevisionStock(producto))
                {
                    nombreProducto = "! " + nombreProducto;
                }

                vector<string> valores = {
                    to_string(producto.getIdProducto()),
                    fila.eanPrincipal.empty() ? "-" : fila.eanPrincipal,
                    fila.categoria,
                    fila.subcategoria,
                    nombreProducto,
                    textoCampo(producto.getMarcaProducto(), "-"),
                    textoCampo(producto.getVariantes(), "-"),
                    textoCampo(producto.getCaracteristicas(), "-"),
                    textoCampo(producto.getEnvase(), "-"),
                    textoCampo(producto.getContenido(), "-"),
                    textoCampo(producto.getUnidad(), "-"),
                    to_string(unidadesPack),
                    verPrecios ? dinero(producto.getPrecio()) : "---",
                    to_string(producto.getStockMinimo()),
                    to_string(producto.getStockObjetivo()),
                    to_string(producto.getStockActual()),
                    textoCampo(producto.getObservacion(), "-")
                };
                cout << construirFila(valores) << endl;
            }
        }

        cout << separador << endl;
        if (!verPrecios)
        {
            cout << " Precios ocultos para su rol." << endl;
        }
        if (hayProductosParaRevisar)
        {
            cout << " ! = producto con stock para revisar." << endl;
        }
        cout << Consola::recortar(
            "[N/P] Pagina | [B] Buscar | [F] Filtrar | [L] Limpiar | [T] Menu rapido | [0] Salir",
            Consola::ancho() - 4) << flush;

        int tecla = Selector::leerTecla();

        if (tecla == Selector::TECLA_REDIMENSION)
        {
            recalcularTabla();
            continue;
        }

        if (tecla == 'n' || tecla == 'N' || tecla == Selector::TECLA_DERECHA || tecla == Selector::TECLA_ABAJO)
        {
            if (paginaActual + 1 < totalPaginas)
            {
                paginaActual++;
            }
        }
        else if (tecla == 'p' || tecla == 'P' || tecla == Selector::TECLA_IZQUIERDA || tecla == Selector::TECLA_ARRIBA)
        {
            if (paginaActual > 0)
            {
                paginaActual--;
            }
        }
        else if (tecla == 'b' || tecla == 'B' || tecla == '/')
        {
            string busqueda;
            if (!Entrada::leerTextoLibre("Buscar (Enter = todos): ", busqueda, false, ""))
            {
                break;
            }
            filtroTexto = busqueda;
            paginaActual = 0;
        }
        else if (tecla == 'f' || tecla == 'F')
        {
            vector<pair<int, string>> opcionesCategorias;
            opcionesCategorias.push_back(make_pair(0, "Todas las categorias"));
            for (const auto& categoria : categorias)
            {
                opcionesCategorias.push_back(make_pair(categoria.id, categoria.nombre));
            }

            int categoriaElegida = Selector::elegirOpcion("Filtrar por categoria", opcionesCategorias);
            if (categoriaElegida == Selector::CANCELADO)
            {
                continue;
            }

            int nuevaCategoria = categoriaElegida;
            int nuevaSubcategoria = 0;

            if (nuevaCategoria != 0)
            {
                vector<pair<int, string>> opcionesSubcategorias;
                opcionesSubcategorias.push_back(make_pair(0, "Todas las subcategorias"));
                for (const auto& subcategoria : subcategorias)
                {
                    if (subcategoria.idCategoria == nuevaCategoria)
                    {
                        opcionesSubcategorias.push_back(make_pair(subcategoria.id, subcategoria.nombre));
                    }
                }

                int subcategoriaElegida = Selector::elegirOpcion("Filtrar por subcategoria", opcionesSubcategorias);
                if (subcategoriaElegida == Selector::CANCELADO)
                {
                    continue;
                }
                nuevaSubcategoria = subcategoriaElegida;
            }

            filtroCategoria = nuevaCategoria;
            filtroSubcategoria = nuevaSubcategoria;
            paginaActual = 0;
        }
        else if (tecla == 'l' || tecla == 'L')
        {
            filtroTexto.clear();
            filtroCategoria = 0;
            filtroSubcategoria = 0;
            paginaActual = 0;
        }
        else if (tecla == '0' || tecla == Selector::TECLA_ENTER ||
                 tecla == Selector::TECLA_ESCAPE || tecla == Selector::TECLA_FIN)
        {
            break;
        }
    }
}

bool GestorBaseDatos::buscarPorProducto(const char* eanBuscado)
{
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    auto eans = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == string(eanBuscado)));
    if (eans.empty())
    {
        cout << endl << "[!] El EAN " << eanBuscado << " NO esta registrado en el almacen." << endl;
        Consola::pausa();
        return false;
    }

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdProducto) == eans.front().getIdProductoorigen()));

    if (productos.empty())
    {
        cout << endl << "[!] El EAN " << eanBuscado << " existe, pero su producto no esta en la base." << endl;
        Consola::pausa();
        return false;
    }

    cout << endl << "[OK] El EAN " << eanBuscado << " SI esta registrado en el almacen." << endl;

    for (auto &prod : productos)
    {
        cout << endl << "----------------------------------------" << endl;
        cout << "Producto : " << prod.getNombreProducto() << endl;
        cout << "Marca    : " << prod.getMarcaProducto() << endl;
        if (verPrecios)
        {
            cout << "Precio   : $" << dinero(prod.getPrecio()) << endl;
        }
        cout << "Stock    : " << prod.getStockActual() << endl;
        cout << "----------------------------------------" << endl;
    }
    Consola::pausa();
    return true;
}

void GestorBaseDatos::mostrarBD(int limite)
{
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    auto productos = storage.get_all<Productos>(
        order_by(&Productos::getNombreProducto),
        limit(limite));

    Consola::pantallaTitulo("BASE DE ALMACEN - PRODUCTOS");

    if (productos.empty())
    {
        cout << " No hay productos cargados en la base de datos." << endl;
    }

    for (auto &prod : productos)
    {
        cout << " [" << eanPrincipalDeProducto(prod.getIdProducto()) << "] " << prod.getNombreProducto();
        if (verPrecios)
        {
            cout << " | $" << dinero(prod.getPrecio());
        }
        cout << " | Stock: " << prod.getStockActual() << endl;
    }

    cout << "================================================================================" << endl;
    Consola::pausa();
}

void GestorBaseDatos::buscarCategoria(int idBuscadocat)
{
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    auto categorias = storage.get_all<CategoriaORM>(where(c(&CategoriaORM::id) == idBuscadocat));
    if (categorias.empty())
    {
        cout << endl << "[!] No se encontro la categoria con ID: " << idBuscadocat << endl;
        Consola::pausa();
        return;
    }

    CategoriaORM categoria = categorias.front();

    Consola::pantallaTitulo(
        "CATEGORIA: " + categoria.nombre + " (ID: " + to_string(idBuscadocat) + ")");

    auto subcategorias = storage.get_all<SubcategoriaORM>(
        where(c(&SubcategoriaORM::idCategoria) == idBuscadocat),
        order_by(&SubcategoriaORM::nombre));

    if (subcategorias.empty())
    {
        cout << "  (La categoria no tiene subcategorias cargadas)" << endl;
    }

    for (auto &sub : subcategorias)
    {
        cout << endl << "  -- Subcategoria: " << sub.nombre << endl;

        auto productos = storage.get_all<Productos>(
            where(c(&Productos::getIdSubcategoria) == sub.id),
            order_by(&Productos::getNombreProducto));

        if (productos.empty())
        {
            cout << "     (No hay productos registrados en esta subcategoria)" << endl;
        }

        for (auto &prod : productos)
        {
            string nombreProducto = prod.getNombreProducto();
            if (productoRequiereRevisionStock(prod))
            {
                nombreProducto = "! " + nombreProducto;
            }

            cout << "     * [" << eanPrincipalDeProducto(prod.getIdProducto()) << "] "
                 << nombreProducto;
            if (verPrecios)
            {
                cout << " | $" << dinero(prod.getPrecio());
            }
            cout << " | Stock: " << prod.getStockActual();
            if (productoRequiereRevisionStock(prod))
            {
                cout << " | REVISAR STOCK";
            }
            cout << endl;
        }
    }

    Consola::escribirLinea('=');
    Consola::pausa();
}

int GestorBaseDatos::elegirCategoria(const string& titulo)
{
    auto storage = crearStorageAlmacen();

    auto categorias = storage.get_all<CategoriaORM>(order_by(&CategoriaORM::id));
    if (categorias.empty())
    {
        cout << "No hay categorias cargadas en la base de datos." << endl;
        Consola::pausa();
        return Selector::CANCELADO;
    }

    vector<pair<int, string>> lista;
    for (auto &cat : categorias)
    {
        lista.push_back(make_pair(cat.id, cat.nombre));
    }

    return Selector::elegirDeLista(titulo, lista);
}

int GestorBaseDatos::elegirSubcategoria(int idCategoria)
{
    auto storage = crearStorageAlmacen();

    auto subcategorias = storage.get_all<SubcategoriaORM>(
        where(c(&SubcategoriaORM::idCategoria) == idCategoria),
        order_by(&SubcategoriaORM::id));

    if (subcategorias.empty())
    {
        cout << "La categoria elegida no tiene subcategorias cargadas." << endl;
        Consola::pausa();
        return Selector::CANCELADO;
    }

    vector<pair<int, string>> lista;
    for (auto &sub : subcategorias)
    {
        lista.push_back(make_pair(sub.id, sub.nombre));
    }

    return Selector::elegirDeLista("Alta de producto - Elegir subcategoria", lista);
}

string GestorBaseDatos::elegirUnidad()
{
    auto storage = crearStorageAlmacen();

    vector<string> unidades;
    auto listaSistema = storage.get_all<ListasDeSistema>();
    if (!listaSistema.empty())
    {
        unidades = separarLista(listaSistema.front().getUnidadMedicon());
    }

    if (unidades.empty())
    {
        unidades = {"UNIDAD", "G", "KG", "ML", "L"};
    }

    vector<pair<int, string>> opciones;
    for (size_t i = 0; i < unidades.size(); i++)
    {
        opciones.push_back(make_pair(static_cast<int>(i) + 1, unidades[i]));
    }

    int elegida = Selector::elegirOpcion("Alta de producto - Unidad", opciones);
    if (elegida >= 1 && elegida <= static_cast<int>(unidades.size()))
    {
        return unidades[elegida - 1];
    }

    return "";
}

ClaseUsuarios GestorBaseDatos::validarUsuario()
{
    struct BloqueoMenuRapido
    {
        BloqueoMenuRapido() { Selector::establecerMenuRapido(false); }
        ~BloqueoMenuRapido() { Selector::establecerMenuRapido(true); }
    } bloqueoMenuRapido;

    auto traaerUsuario = crearStorageAlmacen();
    auto UsuariosBd = traaerUsuario.get_all<ClaseUsuarios>(order_by(&ClaseUsuarios::getIdUsuario));
    if (UsuariosBd.empty())
    {
        cout << "NO HAY USUARIOS CARGADOS!!" << endl;
        Consola::pausa();
        return ClaseUsuarios();
    }

    // 1. Llenamos el vector para el Selector (reemplaza tu for con cout)
    vector<pair<int, string>> opcionesUsuarios;
    for (auto &users : UsuariosBd)
    {
        string etiqueta = users.getNombreUsuario() + " " + users.getApellidoUsuario()
                        + " (" + users.getRolUsuario() + ")";
        opcionesUsuarios.push_back({users.getIdUsuario(), etiqueta});
    }
    opcionesUsuarios.push_back({0, "Cancelar / Salir"});

    // 2. Reemplaza todo tu do-while anterior
    while (true)
    {
        int idElegido = Selector::elegirOpcion("INICIO DE SESION - SELECCIONE USUARIO", opcionesUsuarios);

        if (idElegido == Selector::CANCELADO || idElegido == 0)
        {
            cout << "Inicio de sesion cancelado." << endl;
            Consola::pausa();
            return ClaseUsuarios();
        }

        // Buscamos el usuario elegido en la lista que ya trajimos de SQLite
        ClaseUsuarios usuarioSeleccionado;
        for (auto &users : UsuariosBd)
        {
            if (users.getIdUsuario() == idElegido)
            {
                usuarioSeleccionado = users;
                break;
            }
        }

        // Pedimos solo la contraseña para ese usuario
        Consola::pantallaTitulo(
            "INICIO DE SESION",
            "Usuario: " + usuarioSeleccionado.getNombreUsuario() + " " + usuarioSeleccionado.getApellidoUsuario() + " | 0 para volver");

        string contraseniaUser;
        bool volverALista = false;

        while (true)
        {
            contraseniaUser = Entrada::leerPassword("Contrasena (0 para volver): ");

            if (contraseniaUser == "0")
            {
                volverALista = true;
                break;
            }

            if (!contraseniaUser.empty())
            {
                break;
            }

            cout << "La contrasena no puede quedar vacia." << endl;
        }

        if (volverALista)
        {
            continue; // Vuelve a mostrar la lista de usuarios
        }

        // Validamos directo contra el usuario seleccionado
        if (usuarioSeleccionado.getPassword() == contraseniaUser)
        {
            cout << "\nUSUARIO INGRESADO CON EXITO!!" << endl;
            Consola::pausa();
            return usuarioSeleccionado;
        }
        else
        {
            cout << "\nError: contrasena incorrecta. Vuelva a intentar..." << endl;
            Consola::pausa();
        }
    }
}

void GestorBaseDatos::correccionStockGeneral()
{
    ClaseUsuarios userActual = ClaseUsuarios::getUsuarioLogeado();
    Menus menusin;
    
    if (userActual.getRolUsuario() != "ADMINISTRADOR" && userActual.getRolUsuario() != "LOGISTICA")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para corregir el stock:" << endl;
        cout << "Usuario: " << userActual.getNombreUsuario() << endl;
        cout << "Su rol de " << userActual.getRolUsuario() << " no esta autorizado:" << endl;
        cout << "Volviendo al menu" <<endl;
        Consola::pausa();
        menusin.Menugeneral();
        cout << "==============================" << endl;
        return;
    }

    auto storage = crearStorageAlmacen();

    Selector::pantallaSeccion("CORREGIR STOCK", "Elija motivo, cantidad y direccion | 0: cancelar");

    Productos producto;
    string eanProducto;
    if (!elegirProductoOperacion("Corregir stock", producto, eanProducto))
    {
        cout << "Correccion cancelada." << endl;
        Consola::pausa();
        return;
    }

    auto listaSistema = storage.get_all<ListasDeSistema>();

    vector<string> motivos;
    if (!listaSistema.empty())
    {
        motivos = separarLista(listaSistema.front().getmotivoCorreccion());
    }
    if (motivos.empty())
    {
        motivos = {"ROTURA", "VENCIMIENTO", "DIFERENCIA DE INVENTARIO",
                   "ERROR DE CARGA", "PÉRDIDA / ROBO", "OTRO"};
    }

    vector<pair<int, string>> opcionesMotivo;
    for (size_t i = 0; i < motivos.size(); i++)
    {
        opcionesMotivo.push_back(make_pair((int)i + 1, motivos[i]));
    }

    string motivo = "OTRO";
    int motivoElegido = Selector::elegirOpcion("Corregir stock - Motivo", opcionesMotivo);
    if (motivoElegido == Selector::CANCELADO)
    {
        cout << "Correccion cancelada." << endl;
        Consola::pausa();
        return;
    }
    if (motivoElegido >= 1 && motivoElegido <= (int)motivos.size())
    {
        motivo = motivos[motivoElegido - 1];
    }

    cout << endl << "Producto: " << producto.getNombreProducto() << endl;
    cout << "Stock actual: " << producto.getStockActual() << " unidades." << endl;

    int cantidad = 0;
    if (!Entrada::leerEntero("Cantidad a corregir (0 para cancelar): ", cantidad, 0, 1000000000))
    {
        cout << endl << "Sin entrada. Correccion cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (cantidad == 0)
    {
        cout << "Correccion cancelada." << endl;
        Consola::pausa();
        return;
    }

    vector<string> direcciones;
    if (!listaSistema.empty())
    {
        direcciones = separarLista(listaSistema.front().getDireccionstock());
    }
    if (direcciones.empty())
    {
        direcciones = {"SUMA", "RESTA"};
    }

    vector<pair<int, string>> opcionesDireccion;
    for (size_t i = 0; i < direcciones.size(); i++)
    {
        opcionesDireccion.push_back(make_pair((int)i + 1, direcciones[i]));
    }

    string direccion = "SUMA";
    int direccionElegida = Selector::elegirOpcion("Corregir stock - Direccion", opcionesDireccion);
    if (direccionElegida == Selector::CANCELADO)
    {
        cout << "Correccion cancelada." << endl;
        Consola::pausa();
        return;
    }
    if (direccionElegida >= 1 && direccionElegida <= (int)direcciones.size())
    {
        direccion = direcciones[direccionElegida - 1];
    }

    int stockAnterior = producto.getStockActual();
    int stockResultante = (direccion == "RESTA")
        ? stockAnterior - cantidad
        : stockAnterior + cantidad;

    if (stockResultante < 0)
    {
        cout << "Atencion: el stock quedaria negativo (" << stockResultante << ")." << endl;
        if (!Selector::confirmar("¿Desea continuar igual?"))
        {
            cout << "Correccion cancelada." << endl;
            Consola::pausa();
            return;
        }
    }

    CorreccionStock correccion;
    correccion.setIdCorreccion(0);
    correccion.ingresarFechaHoraActual();
    correccion.setCodigoInterno(producto.getIdProducto());
    correccion.setProductoEan(eanProducto);
    correccion.setProductoCorregido(producto.getNombreProducto());
    correccion.setStockActual(stockAnterior);
    correccion.setListaDeSistemas(motivo);
    correccion.setCantidadCorregida(cantidad);
    correccion.setDireccion(direccion);
    correccion.setStockResultante(stockResultante);
    correccion.setUsuarioCorreccion(userActual.getNombreUsuario() + " " + userActual.getApellidoUsuario());
    correccion.setIdMovimiento(0);

    try
    {
        storage.transaction([&]() mutable {

            producto.setStockActual(stockResultante);
            producto.setRevisarStock(stockResultante < 0);
            storage.update(producto);

            int idCorreccion = storage.insert(correccion);

            int impacto = (direccion == "RESTA") ? -cantidad : cantidad;
            MovimientoStock movimiento = armarMovimiento(
                correccion.getFechayHoracorreccion(),
                producto,
                eanProducto,
                "CORRECCIÓN",
                motivo,
                cantidad,
                impacto,
                correccion.getUsuarioCorreccion(),
                "CORRECCIÓN N° " + to_string(idCorreccion));
            int idMovimiento = storage.insert(movimiento);

            correccion.setIdCorreccion(idCorreccion);
            correccion.setIdMovimiento(idMovimiento);
            storage.update(correccion);

            return true;
        });

        cout << endl << "=================== CORRECCION GUARDADA ===================" << endl;
        cout << " Fecha    : " << correccion.getFechaFormateada() << "  Hora: " << correccion.getHoraFormateada() << endl;
        cout << " Producto : " << correccion.getProductoCorregido() << endl;
        cout << " Motivo   : " << correccion.getListaSistema() << endl;
        cout << " Cantidad : " << correccion.getCatnidadcorregida() << " (" << correccion.getDireccion() << ")" << endl;
        cout << " Stock    : " << stockAnterior << " -> " << correccion.getStockResultante() << endl;
        cout << " Usuario  : " << correccion.getUsuarioCorreccion() << endl;
        cout << " ID de movimiento: " << correccion.getIdMovimiento() << endl;
        cout << "===========================================================" << endl;
    }
    catch (const exception &e)
    {
        cout << "ERROR al guardar la correccion: " << e.what() << endl;
    }

    Consola::pausa();
}

void GestorBaseDatos::SubcategoriasMod()
{

    ClaseUsuarios usuarioLogueado = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioLogueado.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para modificar subcategorias." << endl;
        cout << "Usuario: " << usuarioLogueado.getNombreUsuario() << endl;
        cout << "Su rol de " << usuarioLogueado.getRolUsuario() << " no esta autorizado." << endl;
        cout << "Volviendo al menu principal..." <<endl;
        Consola::pausa();
        cout << "==============================" << endl;
        return;
    }

    while (true)
    {
        int opcion = Selector::elegirOpcion(
            "Gestion de subcategorias",
            {
                {1, "Modificar una subcategoria existente"},
                {2, "Crear una nueva subcategoria"},
                {0, "Volver"}
            });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            return;
        }

        auto storage = crearStorageAlmacen();

        if (opcion == 1)
        {
            int idCategoria = elegirCategoria("Modificar subcategoria - Elegir categoria");
            if (idCategoria == Selector::CANCELADO)
            {
                continue;
            }

            auto categorias = storage.get_all<CategoriaORM>(
                where(c(&CategoriaORM::id) == idCategoria));
            string nombreCategoria = categorias.empty()
                ? "SIN CATEGORIA"
                : categorias.front().nombre;

            auto subcategorias = storage.get_all<SubcategoriaORM>(
                where(c(&SubcategoriaORM::idCategoria) == idCategoria),
                order_by(&SubcategoriaORM::id));
            if (subcategorias.empty())
            {
                cout << "La categoria " << nombreCategoria << " no tiene subcategorias." << endl;
                Consola::pausa();
                continue;
            }

            vector<pair<int, string>> lista;
            for (auto& sub : subcategorias)
            {
                lista.push_back(make_pair(sub.id, sub.nombre));
            }

            int idSubcategoria = Selector::elegirDeLista(
                "Modificar subcategoria - Elegir cual",
                lista);
            if (idSubcategoria == Selector::CANCELADO)
            {
                continue;
            }

            SubcategoriaORM subElegida;
            bool encontrada = false;
            for (auto& sub : subcategorias)
            {
                if (sub.id == idSubcategoria)
                {
                    subElegida = sub;
                    encontrada = true;
                    break;
                }
            }

            if (!encontrada)
            {
                cout << "No existe la subcategoria seleccionada." << endl;
                Consola::pausa();
                continue;
            }

            Selector::pantallaSeccion(
                "MODIFICAR SUBCATEGORIA",
                "Categoria: " + nombreCategoria);
            cout << "Nombre actual: " << subElegida.nombre << endl;

            string nuevoNombre;
            if (!Entrada::leerNombreCatalogo("Ingrese el nuevo nombre: ", nuevoNombre))
            {
                cout << "Sin entrada. No se modifico la subcategoria." << endl;
                Consola::pausa();
                continue;
            }

            subElegida.nombre = nuevoNombre;

            try
            {
                storage.update(subElegida);
                cout << "Subcategoria modificada con exito." << endl;
            }
            catch (const exception& e)
            {
                cout << "Error al actualizar la subcategoria: " << e.what() << endl;
            }
            Consola::pausa();
        }
        else if (opcion == 2)
        {
            int idCategoria = elegirCategoria("Nueva subcategoria - Elegir categoria");
            if (idCategoria == Selector::CANCELADO)
            {
                continue;
            }

            auto categorias = storage.get_all<CategoriaORM>(
                where(c(&CategoriaORM::id) == idCategoria));
            string nombreCategoria = categorias.empty()
                ? "SIN CATEGORIA"
                : categorias.front().nombre;

            Selector::pantallaSeccion(
                "NUEVA SUBCATEGORIA",
                "Categoria: " + nombreCategoria);

            string nombre;
            if (!Entrada::leerNombreCatalogo("Nombre de la nueva subcategoria: ", nombre))
            {
                cout << "Sin entrada. No se creo la subcategoria." << endl;
                Consola::pausa();
                continue;
            }

            try
            {
                SubcategoriaORM nueva;
                nueva.id = 0;
                nueva.nombre = nombre;
                nueva.idCategoria = idCategoria;
                int idNueva = storage.insert(nueva);
                cout << "Subcategoria creada con exito. ID: " << idNueva << endl;
            }
            catch (const exception& e)
            {
                cout << "Error al crear la subcategoria: " << e.what() << endl;
            }
            Consola::pausa();
        }
    }
}

void GestorBaseDatos::CategoriasMod()
{
    bool modificado = false;
    ClaseUsuarios usuarioLogueado = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioLogueado.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para modificar categorias:" << endl;
        cout << "Usuario:" << usuarioLogueado.getNombreUsuario() << endl; 
        cout << "Su rol de " << "" << usuarioLogueado.getRolUsuario() << "" << " no esta autorizado:" << endl;
        cout << "==============================" <<endl;
        Consola::pausa();
        return;
    }

    do
    {
        int opcion = Selector::elegirOpcion(
            "Gestion de categorias:",
            {
                {1, "Modificar una categoria existente"},
                {2, "Crear una nueva categoria"},
                {0, "Volver"}
            });

        if (opcion == Selector::CANCELADO)
        {
            return;
        }

        auto storage = crearStorageAlmacen();

        switch (opcion)
        {
            case 1:
            {
                auto categorias = storage.get_all<CategoriaORM>(order_by(&CategoriaORM::id));
                if (categorias.empty())
                {
                    cout << "\nNo hay categorias cargadas en la base de datos para modificar." << endl;
                    Consola::pausa();
                    return;
                }

                vector<pair<int, string>> listaCategorias;
                for (const auto &cat : categorias)
                {
                    listaCategorias.push_back(make_pair(cat.id, cat.nombre));
                }

                int idCategoria = Selector::elegirDeLista("Modificar categoria - Elegir cual", listaCategorias);
                if (idCategoria == Selector::CANCELADO)
                {
                    break;
                }

                CategoriaORM categoriaElegida;
                bool encontrada = false;
                for (const auto &cat : categorias)
                {
                    if (cat.id == idCategoria)
                    {
                        categoriaElegida = cat;
                        encontrada = true;
                        break;
                    }
                }

                if (!encontrada)
                {
                    cout << "No existe ninguna categoria con ID " << idCategoria << endl;
                    Consola::pausa();
                    break;
                }
    
                Selector::pantallaSeccion("MODIFICAR CATEGORIA", "Escriba el nuevo nombre de la categoria");
                cout << "Nombre actual: " << categoriaElegida.nombre << endl;
                string nuevoNombre;
                if (!Entrada::leerNombreCatalogo("Ingrese el nuevo nombre: ", nuevoNombre))
                {
                    cout << "Sin entrada. No se modifico la categoria." << endl;
                    Consola::pausa();
                    break;
                }

                categoriaElegida.nombre = nuevoNombre;
    
                try
                {
                    storage.update(categoriaElegida);
                    cout << "Categoria modificada con exito." << endl;
                }
                catch (const exception &e)
                {
                    cout << "Error al actualizar los datos: " << e.what() << endl;
                }
                Consola::pausa();
                break;
            }
    
            case 2:
            {
                Selector::pantallaSeccion("NUEVA CATEGORIA", "Escriba el nombre de la nueva categoria");
                string nuevoNombre;
                if (!Entrada::leerNombreCatalogo("Ingrese el nombre de la nueva categoria: ", nuevoNombre))
                {
                    cout << "Sin entrada. No se creo la categoria." << endl;
                    Consola::pausa();
                    break;
                }

                try
                {
                    CategoriaORM nuevaCategoria;
                    nuevaCategoria.id = 0;
                    nuevaCategoria.nombre = nuevoNombre;
                    storage.insert(nuevaCategoria);
                    cout << "Categoria creada con exito." << endl;
                }
                catch (const exception &e)
                {
                    cout << "Error al crear la categoria: " << e.what() << endl;
                }
                Consola::pausa();
                break;
            }
    
            case 0:
                return;
    
            default:
                cout << "Opcion no valida." << endl;
                Consola::pausa();
                break;
        }
    } while (!modificado);
    
}

void GestorBaseDatos::AltaDeUsuario(string nombreu, string apellidou, string roluser, string password)
{
    ClaseUsuarios usuarioLogeado = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioLogeado.getRolUsuario() != "ADMINISTRADOR")
    {
          cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para dar de alta usuarios:" << endl;
        cout << "Usuario:" << usuarioLogeado.getNombreUsuario() << endl; 
        cout << "Su rol de " << "" << usuarioLogeado.getRolUsuario() << "" << " no esta autorizado:" << endl;
        cout << "==============================" <<endl;
        Consola::pausa();
        return;
    }

    if (nombreu.empty() || apellidou.empty() || password.empty())
    {
        cout << "ERROR: nombre, apellido y contrasena son obligatorios." << endl;
        return;
    }

    if (!Entrada::esNombrePersonaValido(nombreu) || !Entrada::esNombrePersonaValido(apellidou))
    {
        cout << "ERROR: el nombre y el apellido solo pueden tener letras, espacios, apostrofes, guiones y puntos." << endl;
        return;
    }

    if (roluser != "ADMINISTRADOR" && roluser != "LOGISTICA" && roluser != "VENDEDOR")
    {
        cout << "ERROR: el rol indicado no es valido." << endl;
        return;
    }

    auto storage = crearStorageAlmacen();

    try
    {
        auto existentes = storage.get_all<ClaseUsuarios>(
            where(c(&ClaseUsuarios::getNombreUsuario) == nombreu));
        if (!existentes.empty())
        {
            cout << "Ya existe un usuario con el nombre \"" << nombreu << "\"." << endl;
            return;
        }

        ClaseUsuarios usuario;
        usuario.setNombreUsuario(nombreu);
        usuario.setApellidoUsuario(apellidou);
        usuario.setPassword(password);
        usuario.setRolUsuario(roluser);

        storage.insert(usuario);
        cout << "USUARIO AGREGADO: " << nombreu << " " << apellidou
             << " (" << roluser << ")" << endl;
    }
    catch (const exception &e)
    {
        cout << "ERROR AL INGRESAR AL USUARIO: " << e.what() << endl;
    }
}

bool GestorBaseDatos::AltaDeProducto(Productos& producto, const string& eanPrincipal)
{
    ClaseUsuarios usuarioLogeado = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioLogeado.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede dar de alta productos." << endl;
        return false;
    }

    string eanNormalizado;
    if (!Entrada::parseEan(eanPrincipal, eanNormalizado))
    {
        cout << "ERROR: el EAN debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
        return false;
    }

    if (producto.getNombreProducto().empty())
    {
        cout << "ERROR: el nombre del producto es obligatorio." << endl;
        return false;
    }

    if (!Entrada::esTextoLibreValido(producto.getNombreProducto()) ||
        !Entrada::esTextoLibreValido(producto.getMarcaProducto()) ||
        !Entrada::esTextoLibreValido(producto.getVariantes()) ||
        !Entrada::esTextoLibreValido(producto.getCaracteristicas()) ||
        !Entrada::esTextoLibreValido(producto.getEnvase()) ||
        !Entrada::esTextoLibreValido(producto.getContenido()) ||
        !Entrada::esTextoLibreValido(producto.getUnidad()) ||
        !Entrada::esTextoLibreValido(producto.getObservacion()))
    {
        cout << "ERROR: la ficha del producto contiene caracteres no permitidos." << endl;
        return false;
    }

    if (producto.getUnidad().empty())
    {
        cout << "ERROR: la unidad es obligatoria." << endl;
        return false;
    }

    if (producto.getUnidades() < 1)
    {
        cout << "ERROR: las unidades por pack deben ser mayores a cero." << endl;
        return false;
    }

    if (!std::isfinite(producto.getPrecio()) || producto.getPrecio() < 0.0)
    {
        cout << "ERROR: el precio de venta no es valido." << endl;
        return false;
    }

    if (producto.getStockMinimo() < 0 ||
        producto.getStockObjetivo() < 0 ||
        producto.getStockActual() < 0)
    {
        cout << "ERROR: los stocks no pueden ser negativos." << endl;
        return false;
    }

    if (producto.getStockObjetivo() < producto.getStockMinimo())
    {
        cout << "ERROR: el stock objetivo no puede ser menor al stock minimo." << endl;
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto mismoEan = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanNormalizado));
    if (!mismoEan.empty())
    {
        cout << "Ya existe un producto con el EAN " << eanNormalizado << "." << endl;
        return false;
    }

    try
    {
        storage.transaction([&]() mutable {
            auto secuencias = storage.get_all<SecuenciaORM>(
                where(c(&SecuenciaORM::nombre) == string("producto")));

            SecuenciaORM secuencia;
            if (secuencias.empty())
            {
                /// Respaldo: si la migracion no dejo la fila, se inicializa con
                /// el mayor codigo que aparezca en la base y en el historial.
                int ultimoCodigo = 0;
                auto productosActuales = storage.get_all<Productos>();
                for (auto& actual : productosActuales)
                {
                    ultimoCodigo = std::max(ultimoCodigo, actual.getIdProducto());
                }
                for (auto& movimiento : storage.get_all<MovimientoStock>())
                {
                    ultimoCodigo = std::max(ultimoCodigo, movimiento.getCodigoInterno());
                }
                for (auto& detalle : storage.get_all<DetalleVenta>())
                {
                    int codigoDetalle = 0;
                    if (Entrada::parseEntero(detalle.getCodigoInterno(), codigoDetalle))
                    {
                        ultimoCodigo = std::max(ultimoCodigo, codigoDetalle);
                    }
                }
                for (auto& correccion : storage.get_all<CorreccionStock>())
                {
                    ultimoCodigo = std::max(ultimoCodigo, correccion.getCodigoInterno());
                }

                secuencia.nombre = "producto";
                secuencia.valor = ultimoCodigo;
                storage.insert(secuencia);
            }
            else
            {
                secuencia = secuencias.front();
            }

            secuencia.valor += 1;
            producto.setIdProducto(secuencia.valor);
            storage.update(secuencia);

            producto.setBloqueadoVenta(producto.getStockActual() <= 0);
            producto.setRevisarStock(producto.getStockActual() < 0);
            storage.insert(producto);

            /// El EAN con el que se da de alta queda como principal.
            EanProductos ean;
            ean.setEanProductos(eanNormalizado);
            ean.setIdProductoorigen(producto.getIdProducto());
            ean.setEanEsPrincipal(true);
            ean.setEanEsAdicional(false);
            storage.insert(ean);

            if (producto.getStockActual() > 0)
            {
                MovimientoStock movimiento = armarMovimiento(
                    fechaHoraActual(),
                    producto,
                    eanNormalizado,
                    "ALTA INICIAL",
                    "ALTA DE PRODUCTO",
                    producto.getStockActual(),
                    producto.getStockActual(),
                    usuarioLogeado.getNombreUsuario() + " " + usuarioLogeado.getApellidoUsuario(),
                    "ALTA PRODUCTO N° " + to_string(producto.getIdProducto()));
                storage.insert(movimiento);
            }

            return true;
        });
    }
    catch (const exception &e)
    {
        cout << "ERROR al guardar el producto: " << e.what() << endl;
        return false;
    }

    marcarEanPendienteProcesado(eanNormalizado, producto.getIdProducto());
    return true;
}

bool GestorBaseDatos::buscarProductoPorEan(const string& ean, Productos& producto)
{
    string eanNormalizado;
    if (!Entrada::parseEan(ean, eanNormalizado))
    {
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto eanes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanNormalizado));
    if (eanes.empty())
    {
        return false;
    }

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdProducto) == eanes.front().getIdProductoorigen()));
    if (productos.empty())
    {
        return false;
    }

    producto = productos.front();
    return true;
}

bool GestorBaseDatos::elegirProductoOperacion(const string& titulo, Productos& productoElegido, string& eanLeido, bool registrarPendiente, int modoForzado)
{
    const bool verPrecios = usuarioPuedeVerPrecios();

    int modo = 0;
    if (modoForzado == 1 || modoForzado == 2)
    {
        modo = modoForzado;
    }
    else
    {
        modo = Selector::elegirOpcion(titulo + " - Como buscar el producto",
        {
            {1, "Escanear producto"},
            {2, "Elegir por categoria"},
            {0, "Cancelar"}
        });

        if (modo == Selector::CANCELADO || modo == 0)
        {
            return false;
        }
    }

    if (modo == 1)
    {
        Selector::pantallaSeccion(
            titulo,
            "Escriba el EAN | Enter: elegir por categoria | 0: cancelar");

        string ean;
        if (!Entrada::leerEan("EAN (0 para cancelar): ", ean, true))
        {
            return false;
        }

        if (!buscarProductoPorEan(ean, productoElegido))
        {
            cout << "El EAN " << ean << " no esta registrado." << endl;
            if (registrarPendiente)
            {
                registrarEanPendiente(ean, titulo);
            }
            Consola::pausa();
            return false;
        }

        eanLeido = ean;
        return true;
    }

    auto storage = crearStorageAlmacen();

    auto categorias = storage.get_all<CategoriaORM>(order_by(&CategoriaORM::id));
    if (categorias.empty())
    {
        cout << "No hay categorias cargadas en la base de datos." << endl;
        Consola::pausa();
        return false;
    }

    vector<pair<int, string>> listaCategorias;
    for (auto& cat : categorias)
    {
        listaCategorias.push_back(make_pair(cat.id, cat.nombre));
    }

    int idCategoria = Selector::elegirDeLista(
        titulo + " | Elegir categoria",
        listaCategorias);
    if (idCategoria == Selector::CANCELADO)
    {
        return false;
    }

    auto subcategorias = storage.get_all<SubcategoriaORM>(
        where(c(&SubcategoriaORM::idCategoria) == idCategoria),
        order_by(&SubcategoriaORM::id));
    if (subcategorias.empty())
    {
        cout << "La categoria elegida no tiene subcategorias cargadas." << endl;
        Consola::pausa();
        return false;
    }

    vector<pair<int, string>> listaSubcategorias;
    for (auto& sub : subcategorias)
    {
        listaSubcategorias.push_back(make_pair(sub.id, sub.nombre));
    }

    int idSubcategoria = Selector::elegirDeLista(
        titulo + " | Elegir subcategoria",
        listaSubcategorias);
    if (idSubcategoria == Selector::CANCELADO)
    {
        return false;
    }

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdSubcategoria) == idSubcategoria),
        order_by(&Productos::getNombreProducto));
    if (productos.empty())
    {
        cout << "No hay productos cargados en esa subcategoria." << endl;
        Consola::pausa();
        return false;
    }

    vector<pair<int, string>> listaProductos;
    for (auto& prod : productos)
    {
        ostringstream texto;
        texto << prod.getNombreProducto();
        if (verPrecios)
        {
            texto << " | Precio: $" << dinero(prod.getPrecio());
        }
        texto << " | Stock: " << prod.getStockActual();
        if (productoRequiereRevisionStock(prod))
        {
            texto << " | REVISAR STOCK";
        }
        listaProductos.push_back(make_pair(prod.getIdProducto(), texto.str()));
    }

    int idProducto = Selector::elegirDeLista(
        titulo + " | Elegir producto",
        listaProductos);
    if (idProducto == Selector::CANCELADO)
    {
        return false;
    }

    for (auto& prod : productos)
    {
        if (prod.getIdProducto() == idProducto)
        {
            productoElegido = prod;
            eanLeido = eanPrincipalDeProducto(productoElegido.getIdProducto());
            if (eanLeido.empty())
            {
                eanLeido = "SIN EAN";
            }
            return true;
        }
    }

    return false;
}

void GestorBaseDatos::venderProducto()
{

    
    ClaseUsuarios userComplete = ClaseUsuarios::getUsuarioLogeado();

    if(userComplete.getRolUsuario() != "ADMINISTRADOR" && userComplete.getRolUsuario() != "VENDEDOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para vender:" << endl;
        cout << "Usuario:" << userComplete.getNombreUsuario() << endl; 
        cout << "Su rol de " << "" << userComplete.getRolUsuario() << "" << " no esta autorizado:" << endl;
        cout << "==============================" <<endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    Selector::pantallaSeccion("VENTA INDIVIDUAL", "Elija el producto, la cantidad y registre el pago");

    Productos producto;
    string eanProducto;
    if (!elegirProductoOperacion("Venta individual", producto, eanProducto))
    {
        cout << "Venta cancelada." << endl;
        Consola::pausa();
        return;
    }

    int cantidad = 0;
    Selector::pantallaSeccion(
        "VENTA INDIVIDUAL",
        "Ingrese la cantidad a vender | 0 para cancelar");

    cout << "Producto: " << producto.getNombreProducto() << endl;
    cout << "Stock actual: " << producto.getStockActual() << " unidades." << endl;

    if (!Entrada::leerEntero("Cantidad a vender (0 para cancelar): ", cantidad, 0, 1000000000))
    {
        cout << endl << "Sin entrada. Venta cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (cantidad == 0)
    {
        cout << "Venta cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (cantidad > producto.getStockActual())
    {
        cout << "ATENCION: la cantidad supera el stock actual ("
             << producto.getStockActual() << ")." << endl;
        cout << "La venta dejara stock negativo y el producto quedara marcado para revision." << endl;
    }

    int stockAnterior = producto.getStockActual();

    Ventas venta;
    venta.realizarVenta(producto, cantidad);

    venta.setVendedor(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario());
    cout << "Vendedor: " << venta.getVendedor() << endl;

    venta.setTipoMovimiento("VENTA");

    auto listaSistema = storage.get_all<ListasDeSistema>();

    vector<string> mediosDePago;
    if (!listaSistema.empty())
    {
        mediosDePago = separarLista(listaSistema.front().getMediodePago());
    }
    if (mediosDePago.empty())
    {
        mediosDePago = {"EFECTIVO", "TRANSFERENCIA", "DEBITO", "CREDITO", "QR"};
    }

    auto elegirMedioDePago = [&](double totalVenta, double falta) -> string
    {
        if (mediosDePago.size() == 1)
        {
            return mediosDePago.front();
        }

        vector<pair<int, string>> opcionesMedio;
        for (size_t i = 0; i < mediosDePago.size(); i++)
        {
            opcionesMedio.push_back(make_pair((int)i + 1, mediosDePago[i]));
        }

        string tituloMedio = "Medio de pago | Total a pagar: $" + dinero(totalVenta)
                           + " | Falta: $" + dinero(falta);
        int medioElegido = Selector::elegirOpcion(tituloMedio, opcionesMedio);
        if (medioElegido >= 1 && medioElegido <= (int)mediosDePago.size())
        {
            return mediosDePago[medioElegido - 1];
        }
        return "";
    };

    vector<PagosVenta> pagos;
    long long totalCentavos = std::llround(venta.getTotalVenta() * 100.0);
    long long pagadoCentavos = 0;

    while (pagadoCentavos < totalCentavos)
    {
        long long faltaCentavos = totalCentavos - pagadoCentavos;

        cout << endl;
        cout << "Total de la venta : $" << dinero(venta.getTotalVenta()) << endl;
        cout << "Pagado            : $" << dinero(pagadoCentavos / 100.0) << endl;
        cout << "Falta             : $" << dinero(faltaCentavos / 100.0) << endl;

        string medioDePago = elegirMedioDePago(venta.getTotalVenta(), faltaCentavos / 100.0);
        if (medioDePago.empty())
        {
            cout << "Venta cancelada." << endl;
            Consola::pausa();
            return;
        }

        bool pagoValido = false;
        while (!pagoValido)
        {
            double importe = 0.0;
            bool esEfectivo = (medioDePago == "EFECTIVO");
            double maxImporte = esEfectivo ? 1000000000.0 : (faltaCentavos / 100.0);

            string mensajeImporte = "Importe del pago (Total: $" + dinero(venta.getTotalVenta())
                                  + " | Falta: $" + dinero(faltaCentavos / 100.0)
                                  + ") (0 para cancelar): $";
            if (!Entrada::leerDecimal(mensajeImporte, importe, 0.0, maxImporte))
            {
                cout << endl << "Sin entrada. Venta cancelada." << endl;
                Consola::pausa();
                return;
            }

            long long importeCentavos = std::llround(importe * 100.0);

            if (importeCentavos == 0)
            {
                cout << "Venta cancelada." << endl;
                Consola::pausa();
                return;
            }

            PagosVenta pago;
            pago.setMediodePago(medioDePago);
            pago.setSubtotal(importeCentavos / 100.0);
            pagos.push_back(pago);
            pagadoCentavos += importeCentavos;
            pagoValido = true;
        }
    }

    venta.setTotalPagado(pagadoCentavos / 100.0);
    venta.setDiferenciaPago((pagadoCentavos - totalCentavos) / 100.0);

    DetalleVenta detalleVenta;
    detalleVenta.generarDetalleVTA(producto, cantidad, eanProducto);

    int idVentaGuardada = 0;
    int idMovimientoVenta = 0;
    try
    {
        storage.transaction([&]() mutable {

            VentaORM ventaORM;
            ventaORM.fechaHora = venta.getFechaHoraSQL();
            ventaORM.vendedor = venta.getVendedor();
            ventaORM.totalVenta = venta.getTotalVenta();
            ventaORM.totalPagado = venta.getTotalPagado();
            ventaORM.diferenciaPago = venta.getDiferenciaPago();
            ventaORM.estadoVenta = venta.getEstadoVenta() ? "CONFIRMADA" : "ANULADA";
            ventaORM.tipoMovimiento = venta.getTipoMovimiento();
            ventaORM.anuladaPor = venta.getAnuladaPor();
            ventaORM.fechaHoraAnulacion = venta.getFechaHoraAnulacion();
            ventaORM.motivoAnulacion = venta.getMotivoAnulacion();
            ventaORM.observacion = venta.getObservacion();

            idVentaGuardada = storage.insert(ventaORM);

            detalleVenta.setIdVenta(idVentaGuardada);
            storage.insert(detalleVenta);

            venta.setIdVenta(idVentaGuardada);

            for (auto& pago : pagos)
            {
                pago.setIdVTA(idVentaGuardada);
                storage.insert(pago);
            }

            MovimientoStock movimiento = armarMovimiento(
                venta.getFechaHoraSQL(),
                producto,
                eanProducto,
                "VENTA",
                "",
                cantidad,
                -cantidad,
                venta.getVendedor(),
                "VENTA N° " + to_string(idVentaGuardada));
            idMovimientoVenta = storage.insert(movimiento);

            return true;
        });

        cout << endl << "[Venta guardada en la base de datos - ID " << idVentaGuardada << "]" << endl;
        cout << "[Movimiento de stock ID " << idMovimientoVenta << " - VENTA]" << endl;
    }
    catch (const exception &e)
    {
        cout << "ERROR al guardar la venta en la base: " << e.what() << endl;
        Consola::pausa();
        return;
    }

    Productos productoVerificado = storage.get<Productos>(producto.getIdProducto());

    if (productoVerificado.getStockActual() < 0)
    {
        productoVerificado.setRevisarStock(true);
        storage.update(productoVerificado);
    }

    cout << "Stock actualizado: " << stockAnterior
         << " -> " << productoVerificado.getStockActual()
         << "  (-" << cantidad << ")" << endl;

    venta.mostrarTicket(productoVerificado, cantidad);

    cout << " Pagos:" << endl;
    for (auto& pago : pagos)
    {
        cout << "   " << pago.getMediodePago() << ": $" << dinero(pago.getSubtotal()) << endl;
    }

    if (userComplete.getRolUsuario() == "ADMINISTRADOR" && idVentaGuardada > 0)
    {
        if (Selector::confirmar("¿Desea anular la venta?"))
        {
            vector<string> motivos;
            if (!listaSistema.empty())
            {
                motivos = separarLista(listaSistema.front().getmotivoCorreccion());
            }
            if (motivos.empty())
            {
                motivos = {"ROTURA", "VENCIMIENTO", "DIFERENCIA DE INVENTARIO",
                           "ERROR DE CARGA", "PÉRDIDA / ROBO", "OTRO"};
            }

            vector<pair<int, string>> opcionesMotivo;
            for (size_t i = 0; i < motivos.size(); i++)
            {
                opcionesMotivo.push_back(make_pair((int)i + 1, motivos[i]));
            }

            string motivo = "OTRO";
            int motivoElegido = Selector::elegirOpcion("Motivo de anulacion", opcionesMotivo);
            if (motivoElegido >= 1 && motivoElegido <= (int)motivos.size())
            {
                motivo = motivos[motivoElegido - 1];
            }

            string tipoAnulacion = "ANULACIÓN VENTA";
            if (!listaSistema.empty())
            {
                vector<string> tipos = separarLista(listaSistema.front().getTipoMovimiento());
                for (auto &tipo : tipos)
                {
                    if (tipo == "ANULACIÓN VENTA")
                    {
                        tipoAnulacion = tipo;
                        break;
                    }
                }
            }

            venta.anular(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario(), motivo);
            venta.setTipoMovimiento(tipoAnulacion);

            int idMovimientoAnulacion = 0;
            try
            {
                storage.transaction([&]() mutable {

                    VentaORM ventaAnuladaORM = storage.get<VentaORM>(idVentaGuardada);
                    ventaAnuladaORM.estadoVenta = "ANULADA";
                    ventaAnuladaORM.tipoMovimiento = tipoAnulacion;
                    ventaAnuladaORM.anuladaPor = venta.getAnuladaPor();
                    ventaAnuladaORM.fechaHoraAnulacion = venta.getFechaHoraAnulacion();
                    ventaAnuladaORM.motivoAnulacion = venta.getMotivoAnulacion();
                    ventaAnuladaORM.observacion = venta.getObservacion();
                    storage.update(ventaAnuladaORM);

                    int stockAnulado = productoVerificado.getStockActual() + cantidad;
                    productoVerificado.setStockActual(stockAnulado);
                    productoVerificado.setRevisarStock(stockAnulado < 0);
                    storage.update(productoVerificado);

                    MovimientoStock movimiento = armarMovimiento(
                        venta.getFechaHoraAnulacion(),
                        productoVerificado,
                        eanProducto,
                        tipoAnulacion,
                        motivo,
                        cantidad,
                        cantidad,
                        venta.getAnuladaPor(),
                        "ANULACIÓN VENTA N° " + to_string(idVentaGuardada));
                    idMovimientoAnulacion = storage.insert(movimiento);

                    return true;
                });

                cout << endl << "=======================================================" << endl;
                cout << " ID de venta " << idVentaGuardada << " anulada. Motivo: " << motivo << endl;
                cout << " Anulada por: " << venta.getAnuladaPor() << endl;
                cout << " Stock devuelto - Stock actual: " << productoVerificado.getStockActual() << endl;
                cout << " ID de movimiento: " << idMovimientoAnulacion << endl;
                cout << "=======================================================" << endl;
            }
            catch (const exception &e)
            {
                cout << "ERROR al anular la venta: " << e.what() << endl;
            }
        }
    }

    cout << "Recordatorio: los ajustes manuales de stock los realiza aparte" << endl;
    cout << "un usuario con permisos (ADMINISTRADOR / LOGISTICA)." << endl;
    Consola::pausa();
}

void GestorBaseDatos::venderProductoCarrito()
{
    ClaseUsuarios userComplete = ClaseUsuarios::getUsuarioLogeado();

    if (userComplete.getRolUsuario() != "ADMINISTRADOR" &&
        userComplete.getRolUsuario() != "VENDEDOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para vender:" << endl;
        cout << "Usuario: " << userComplete.getNombreUsuario() << endl;
        cout << "Su rol de " << userComplete.getRolUsuario() << " no esta autorizado." << endl;
        cout << "================================" << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    struct ItemCarrito
    {
        Productos producto;
        int cantidad;
        double subtotal;
        string eanLeido;
    };

    vector<ItemCarrito> carrito;

    auto redondear = [](double importe)
    {
        return std::llround(importe * 100.0) / 100.0;
    };

    auto agregarProductoAlCarrito = [&](const Productos& producto, const string& eanLeido) -> bool
    {
        int yaEnCarrito = 0;
        for (auto& item : carrito)
        {
            if (item.producto.getIdProducto() == producto.getIdProducto())
            {
                yaEnCarrito += item.cantidad;
            }
        }

        int disponible = producto.getStockActual() - yaEnCarrito;

        Selector::pantallaSeccion(
            "AGREGAR PRODUCTO AL CARRITO",
            "Ingrese la cantidad a agregar | 0 para cancelar");

        cout << "Producto: " << producto.getNombreProducto() << endl;
        cout << "Stock disponible: " << disponible << " unidades." << endl;

        int cantidad = 0;
        if (!Entrada::leerEntero("Cantidad a agregar (0 para cancelar): ", cantidad, 0, 1000000000))
        {
            return false;
        }

        if (cantidad == 0)
        {
            return false;
        }

        if (cantidad > disponible)
        {
            cout << "ATENCION: la cantidad supera el stock disponible." << endl;
            cout << "La venta dejara stock negativo y el producto quedara marcado para revision." << endl;
        }

        bool encontrado = false;
        for (auto& item : carrito)
        {
            if (item.producto.getIdProducto() == producto.getIdProducto())
            {
                item.cantidad += cantidad;
                item.producto = producto;
                item.subtotal = redondear(item.producto.getPrecio() * item.cantidad);
                item.eanLeido = eanLeido;
                encontrado = true;
                break;
            }
        }

        if (!encontrado)
        {
            ItemCarrito item;
            item.producto = producto;
            item.cantidad = cantidad;
            item.subtotal = redondear(producto.getPrecio() * cantidad);
            item.eanLeido = eanLeido;
            carrito.push_back(item);
        }

        int unidades = 0;
        double total = 0.0;
        for (auto& item : carrito)
        {
            unidades += item.cantidad;
            total += item.subtotal;
        }

        cout << "Producto agregado al carrito." << endl;
        cout << "Carrito: " << unidades << " unidad(es). Total: $" << dinero(total) << endl;
        return true;
    };

    while (true)
    {
        double totalCarrito = 0.0;
        ostringstream resumen;
        resumen << "Venta multiple" << "\n";

        if (carrito.empty())
        {
            resumen << " Carrito vacio";
        }
        else
        {
            for (size_t i = 0; i < carrito.size(); i++)
            {
                resumen << " " << (i + 1) << ") " << carrito[i].producto.getNombreProducto()
                        << " | Cant: " << carrito[i].cantidad
                        << " | Subtotal: $" << dinero(carrito[i].subtotal) << "\n";
                totalCarrito += carrito[i].subtotal;
            }
            resumen << " TOTAL: $" << dinero(totalCarrito);
        }

        int opcion = Selector::elegirOpcion(resumen.str(),
        {
            {1, "Agregar productos"},
            {2, "Quitar producto"},
            {3, "Cobrar y confirmar"},
            {0, "Cancelar venta"}
        });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            cout << "Venta cancelada." << endl;
            Consola::pausa();
            return;
        }

        bool cobrarAhora = false;

        if (opcion == 1)
        {
            const string ayudaAgregar =
                "Escanee un EAN. Enter = categoria | 0 = volver al carrito | F = finalizar y cobrar";
            Selector::pantallaSeccion("AGREGAR PRODUCTOS", ayudaAgregar);

            while (true)
            {
                string entrada;
                if (!Entrada::leerTextoLibre(
                        "EAN (0 = volver, Enter = categoria, F = cobrar): ",
                        entrada,
                        false,
                        ""))
                {
                    break;
                }

                if (entrada == "F" || entrada == "f")
                {
                    if (carrito.empty())
                    {
                        cout << "El carrito esta vacio." << endl;
                        continue;
                    }
                    cobrarAhora = true;
                    break;
                }

                if (entrada == "0")
                {
                    break;
                }

                if (entrada.empty() || entrada == "C" || entrada == "c")
                {
                    Productos producto;
                    string eanLeido;
                    if (!elegirProductoOperacion("Carrito", producto, eanLeido, true, 2))
                    {
                        Selector::pantallaSeccion("AGREGAR PRODUCTOS", ayudaAgregar);
                        continue;
                    }

                    agregarProductoAlCarrito(producto, eanLeido);
                    Selector::pantallaSeccion("AGREGAR PRODUCTOS", ayudaAgregar);
                    continue;
                }

                string eanNormalizado;
                if (!Entrada::parseEan(entrada, eanNormalizado))
                {
                    cout << "EAN invalido: debe tener entre 8 y 14 digitos y solo numeros." << endl;
                    continue;
                }

                Productos producto;
                if (!buscarProductoPorEan(eanNormalizado, producto))
                {
                    registrarEanPendiente(eanNormalizado, "Carrito");
                    continue;
                }

                agregarProductoAlCarrito(producto, eanNormalizado);
            }

            if (!cobrarAhora)
            {
                continue;
            }
        }
        else if (opcion == 2)
        {
            if (carrito.empty())
            {
                cout << "El carrito esta vacio." << endl;
                Consola::pausa();
                continue;
            }

            vector<pair<int, string>> opciones;
            for (size_t i = 0; i < carrito.size(); i++)
            {
                ostringstream texto;
                texto << carrito[i].producto.getNombreProducto()
                      << " | Cantidad: " << carrito[i].cantidad
                      << " | Subtotal: $" << dinero(carrito[i].subtotal);
                opciones.push_back(make_pair((int)i + 1, texto.str()));
            }

            int elegido = Selector::elegirDeLista(
                "Quitar producto del carrito",
                opciones);
            if (elegido == Selector::CANCELADO)
            {
                continue;
            }

            carrito.erase(carrito.begin() + (elegido - 1));
            cout << "Producto quitado del carrito." << endl;
            Consola::pausa();
        }
        if (opcion == 3 || cobrarAhora)
        {
            Selector::pantallaSeccion("COBRAR VENTA", "Revise el total y registre los pagos");

            if (carrito.empty())
            {
                cout << "El carrito esta vacio." << endl;
                Consola::pausa();
                continue;
            }

            bool productoFaltante = false;
            bool dejaraStockNegativo = false;
            for (auto& item : carrito)
            {
                auto actuales = storage.get_all<Productos>(
                    where(c(&Productos::getIdProducto) == item.producto.getIdProducto()));

                if (actuales.empty())
                {
                    cout << "El producto " << item.producto.getNombreProducto() << " ya no existe." << endl;
                    productoFaltante = true;
                    continue;
                }

                Productos actual = actuales.front();
                if (actual.getStockActual() < item.cantidad)
                {
                    cout << "ATENCION: " << actual.getNombreProducto()
                         << " tiene stock " << actual.getStockActual()
                         << " y se venden " << item.cantidad << "." << endl;
                    dejaraStockNegativo = true;
                }
            }

            if (productoFaltante)
            {
                Consola::pausa();
                continue;
            }

            if (dejaraStockNegativo)
            {
                cout << "La venta dejara stock negativo. Los productos afectados quedaran marcados para revision." << endl;
            }

            long long totalCentavos = 0;
            for (auto& item : carrito)
            {
                totalCentavos += std::llround(item.subtotal * 100.0);
            }
            double total = totalCentavos / 100.0;

            auto listaSistema = storage.get_all<ListasDeSistema>();

            vector<string> mediosDePago;
            if (!listaSistema.empty())
            {
                mediosDePago = separarLista(listaSistema.front().getMediodePago());
            }
            if (mediosDePago.empty())
            {
                mediosDePago = {"EFECTIVO", "TRANSFERENCIA", "DEBITO", "CREDITO", "QR"};
            }

            auto elegirMedioDePago = [&](double totalVenta, double falta) -> string
            {
                if (mediosDePago.size() == 1)
                {
                    return mediosDePago.front();
                }

                vector<pair<int, string>> opcionesMedio;
                for (size_t i = 0; i < mediosDePago.size(); i++)
                {
                    opcionesMedio.push_back(make_pair((int)i + 1, mediosDePago[i]));
                }

                string tituloMedio = "Medio de pago | Total a pagar: $" + dinero(totalVenta)
                                   + " | Falta: $" + dinero(falta);
                int medioElegido = Selector::elegirOpcion(tituloMedio, opcionesMedio);
                if (medioElegido >= 1 && medioElegido <= (int)mediosDePago.size())
                {
                    return mediosDePago[medioElegido - 1];
                }
                return "";
            };

            vector<PagosVenta> pagos;
            long long pagadoCentavos = 0;
            bool cobroCancelado = false;

            while (pagadoCentavos < totalCentavos)
            {
                long long faltaCentavos = totalCentavos - pagadoCentavos;

                cout << endl;
                cout << "Total de la venta : $" << dinero(total) << endl;
                cout << "Pagado            : $" << dinero(pagadoCentavos / 100.0) << endl;
                cout << "Falta             : $" << dinero(faltaCentavos / 100.0) << endl;

                string medioDePago = elegirMedioDePago(total, faltaCentavos / 100.0);
                if (medioDePago.empty())
                {
                    cobroCancelado = true;
                    break;
                }

                bool pagoValido = false;
                while (!pagoValido)
                {
                    double importe = 0.0;
                    bool esEfectivo = (medioDePago == "EFECTIVO");
                    double maxImporte = esEfectivo ? 1000000000.0 : (faltaCentavos / 100.0);

                    string mensajeImporte = "Importe del pago (Total: $" + dinero(total)
                                          + " | Falta: $" + dinero(faltaCentavos / 100.0)
                                          + ") (0 para volver al carrito): $";
                    if (!Entrada::leerDecimal(mensajeImporte, importe, 0.0, maxImporte))
                    {
                        cobroCancelado = true;
                        break;
                    }

                    long long importeCentavos = std::llround(importe * 100.0);

                    if (importeCentavos == 0)
                    {
                        cobroCancelado = true;
                        break;
                    }

                    PagosVenta pago;
                    pago.setMediodePago(medioDePago);
                    pago.setSubtotal(importeCentavos / 100.0);
                    pagos.push_back(pago);
                    pagadoCentavos += importeCentavos;
                    pagoValido = true;
                }

                if (cobroCancelado)
                {
                    break;
                }
            }

            if (cobroCancelado)
            {
                cout << "Cobro cancelado. Volviendo al carrito." << endl;
                Consola::pausa();
                continue;
            }

            Ventas venta;
            venta.ingresarFechaHoraActual();
            venta.setVendedor(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario());
            venta.setTotalVenta(total);
            venta.setTotalPagado(pagadoCentavos / 100.0);
            venta.setDiferenciaPago((pagadoCentavos - totalCentavos) / 100.0);
            venta.setEstadoVenta(true);
            venta.setTipoMovimiento("VENTA");

            int idVentaGuardada = 0;

            try
            {
                storage.transaction([&]() mutable {

                    VentaORM ventaORM;
                    ventaORM.fechaHora = venta.getFechaHoraSQL();
                    ventaORM.vendedor = venta.getVendedor();
                    ventaORM.totalVenta = venta.getTotalVenta();
                    ventaORM.totalPagado = venta.getTotalPagado();
                    ventaORM.diferenciaPago = venta.getDiferenciaPago();
                    ventaORM.estadoVenta = "CONFIRMADA";
                    ventaORM.tipoMovimiento = "VENTA";

                    idVentaGuardada = storage.insert(ventaORM);
                    venta.setIdVenta(idVentaGuardada);

                    for (auto& item : carrito)
                    {
                        DetalleVenta detalle;
                        detalle.setIdDetalle(0);
                        detalle.setIdVenta(idVentaGuardada);
                        detalle.setCodigoInterno(to_string(item.producto.getIdProducto()));
                        detalle.setEanD(item.eanLeido);
                        detalle.setProductoSnapshot(item.producto.getNombreProducto());
                        detalle.setPrecio(item.producto.getPrecio());
                        detalle.setCantidadP(item.cantidad);
                        detalle.setSubTotal(item.subtotal);
                        storage.insert(detalle);

                        MovimientoStock movimiento = armarMovimiento(
                            venta.getFechaHoraSQL(),
                            item.producto,
                            item.eanLeido,
                            "VENTA",
                            "",
                            item.cantidad,
                            -item.cantidad,
                            venta.getVendedor(),
                            "VENTA N° " + to_string(idVentaGuardada));
                        storage.insert(movimiento);
                    }

                    for (auto& pago : pagos)
                    {
                        pago.setIdVTA(idVentaGuardada);
                        storage.insert(pago);
                    }

                    return true;
                });
            }
            catch (const exception& e)
            {
                cout << "ERROR al guardar la venta: " << e.what() << endl;
                Consola::pausa();
                continue;
            }

            for (auto& item : carrito)
            {
                auto actuales = storage.get_all<Productos>(
                    where(c(&Productos::getIdProducto) == item.producto.getIdProducto()));
                if (!actuales.empty() && actuales.front().getStockActual() < 0)
                {
                    Productos actual = actuales.front();
                    actual.setRevisarStock(true);
                    storage.update(actual);
                }
            }

            Selector::pantallaSeccion("TICKET DE VENTA", "Revise el detalle de la venta");
            cout << " ID de venta : " << idVentaGuardada << endl;
            cout << " Fecha    : " << venta.getFechaFormateada() << "  Hora: " << venta.getHoraFormateada() << endl;
            cout << " Vendedor : " << venta.getVendedor() << endl;
            cout << " -------------------------------------------------------" << endl;

            for (auto& item : carrito)
            {
                cout << " Producto : " << item.producto.getNombreProducto() << endl;
                cout << " EAN      : " << item.eanLeido << endl;
                cout << " Cantidad : " << item.cantidad << endl;
                cout << " Precio   : $" << dinero(item.producto.getPrecio()) << endl;
                cout << " Subtotal : $" << dinero(item.subtotal) << endl;
                cout << " -------------------------------------------------------" << endl;
            }

            cout << " TOTAL    : $" << dinero(total) << endl;
            cout << " Pagado   : $" << dinero(venta.getTotalPagado()) << endl;
            if (venta.getDiferenciaPago() > 0.0)
            {
                cout << " Diferencia de pago: $" << dinero(venta.getDiferenciaPago()) << " (vuelto)" << endl;
            }
            else if (venta.getDiferenciaPago() < 0.0)
            {
                cout << " Diferencia de pago: $" << dinero(-venta.getDiferenciaPago()) << " (falta)" << endl;
            }
            else
            {
                cout << " Diferencia de pago: $0.00 (pago exacto)" << endl;
            }
            cout << " Estado   : CONFIRMADA" << endl;
            cout << " Movimiento: VENTA" << endl;
            cout << " Pagos:" << endl;
            for (auto& pago : pagos)
            {
                cout << "   " << pago.getMediodePago() << ": $" << dinero(pago.getSubtotal()) << endl;
            }

            cout << " Stock restante:" << endl;
            for (auto& item : carrito)
            {
                auto actual = storage.get<Productos>(item.producto.getIdProducto());
                cout << "   " << actual.getNombreProducto() << ": " << actual.getStockActual() << " unidades" << endl;
            }
            cout << "=======================================================" << endl;

            if (userComplete.getRolUsuario() == "ADMINISTRADOR")
            {
                if (Selector::confirmar("¿Desea anular la venta?"))
                {
                    vector<string> motivos;
                    if (!listaSistema.empty())
                    {
                        motivos = separarLista(listaSistema.front().getmotivoCorreccion());
                    }
                    if (motivos.empty())
                    {
                        motivos = {"ROTURA", "VENCIMIENTO", "DIFERENCIA DE INVENTARIO",
                                   "ERROR DE CARGA", "PÉRDIDA / ROBO", "OTRO"};
                    }

                    vector<pair<int, string>> opcionesMotivo;
                    for (size_t i = 0; i < motivos.size(); i++)
                    {
                        opcionesMotivo.push_back(make_pair((int)i + 1, motivos[i]));
                    }

                    string motivo = "OTRO";
                    int motivoElegido = Selector::elegirOpcion("Motivo de anulacion", opcionesMotivo);
                    if (motivoElegido >= 1 && motivoElegido <= (int)motivos.size())
                    {
                        motivo = motivos[motivoElegido - 1];
                    }

                    venta.anular(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario(), motivo);

                    int movimientosAnulacion = 0;
                    try
                    {
                        storage.transaction([&]() mutable {

                            VentaORM ventaAnuladaORM = storage.get<VentaORM>(idVentaGuardada);
                            ventaAnuladaORM.estadoVenta = "ANULADA";
                            ventaAnuladaORM.tipoMovimiento = "ANULACIÓN VENTA";
                            ventaAnuladaORM.anuladaPor = venta.getAnuladaPor();
                            ventaAnuladaORM.fechaHoraAnulacion = venta.getFechaHoraAnulacion();
                            ventaAnuladaORM.motivoAnulacion = venta.getMotivoAnulacion();
                            ventaAnuladaORM.observacion = venta.getObservacion();
                            storage.update(ventaAnuladaORM);

                            for (auto& item : carrito)
                            {
                                MovimientoStock movimiento = armarMovimiento(
                                    venta.getFechaHoraAnulacion(),
                                    item.producto,
                                    item.eanLeido,
                                    "ANULACIÓN VENTA",
                                    motivo,
                                    item.cantidad,
                                    item.cantidad,
                                    venta.getAnuladaPor(),
                                    "ANULACIÓN VENTA N° " + to_string(idVentaGuardada));
                                storage.insert(movimiento);
                                movimientosAnulacion++;

                                Productos actualAnulado = storage.get<Productos>(item.producto.getIdProducto());
                                if (actualAnulado.getStockActual() >= 0 && actualAnulado.getRevisarStock())
                                {
                                    actualAnulado.setRevisarStock(false);
                                    storage.update(actualAnulado);
                                }
                            }

                            return true;
                        });
                    }
                    catch (const exception& e)
                    {
                        cout << "ERROR al anular la venta: " << e.what() << endl;
                        Consola::pausa();
                    }

                    cout << endl << " ID de venta " << idVentaGuardada << " anulada. Motivo: " << motivo << endl;
                    cout << " Movimientos de anulacion: " << movimientosAnulacion << endl;
                    cout << " Stock restante:" << endl;
                    for (auto& item : carrito)
                    {
                        auto actual = storage.get<Productos>(item.producto.getIdProducto());
                        cout << "   " << actual.getNombreProducto() << ": " << actual.getStockActual() << " unidades" << endl;
                    }
                    Consola::pausa();
                }
            }

            Consola::pausa();
            return;
        }
    }
}

bool GestorBaseDatos::elegirProductoDeInventario(const string& titulo, const vector<string>& resumenCarrito, Productos& productoElegido, string& eanLeido)
{
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    map<int, string> eanPrincipalPorProducto;
    auto eanesPrincipales = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanEsPrincipal) == true));
    for (auto& ean : eanesPrincipales)
    {
        eanPrincipalPorProducto[ean.getIdProductoorigen()] = ean.getEanProductos();
    }

    auto categorias = storage.get_all<CategoriaORM>(order_by(&CategoriaORM::id));
    map<int, string> nombreCategoria;
    for (auto& cat : categorias)
    {
        nombreCategoria[cat.id] = cat.nombre;
    }

    auto subcategorias = storage.get_all<SubcategoriaORM>(order_by(&SubcategoriaORM::id));
    map<int, pair<string, int>> datosSubcategoria;
    for (auto& sub : subcategorias)
    {
        datosSubcategoria[sub.id] = make_pair(sub.nombre, sub.idCategoria);
    }

    struct FilaVenta
    {
        Productos producto;
        int idCategoria;
        int idSubcategoria;
        string categoria;
        string subcategoria;
        string eanPrincipal;
    };

    vector<FilaVenta> inventario;
    for (auto& producto : storage.get_all<Productos>())
    {
        FilaVenta fila;
        fila.producto = producto;
        fila.idCategoria = 0;
        fila.idSubcategoria = producto.getIdSubcategoria();
        fila.categoria = "SIN CATEGORIA";
        fila.subcategoria = "SIN SUBCATEGORIA";

        auto subcategoriaEncontrada = datosSubcategoria.find(producto.getIdSubcategoria());
        if (subcategoriaEncontrada != datosSubcategoria.end())
        {
            fila.idCategoria = subcategoriaEncontrada->second.second;
            fila.subcategoria = subcategoriaEncontrada->second.first;

            auto categoriaEncontrada = nombreCategoria.find(fila.idCategoria);
            if (categoriaEncontrada != nombreCategoria.end())
            {
                fila.categoria = categoriaEncontrada->second;
            }
        }

        auto eanEncontrado = eanPrincipalPorProducto.find(producto.getIdProducto());
        if (eanEncontrado != eanPrincipalPorProducto.end())
        {
            fila.eanPrincipal = eanEncontrado->second;
        }

        inventario.push_back(fila);
    }

    if (inventario.empty())
    {
        cout << "No hay productos cargados en la base de almacen." << endl;
        Consola::pausa();
        return false;
    }

    std::sort(inventario.begin(), inventario.end(),
        [](const FilaVenta& a, const FilaVenta& b)
        {
            if (a.idCategoria != b.idCategoria)
            {
                return a.idCategoria < b.idCategoria;
            }
            if (a.idSubcategoria != b.idSubcategoria)
            {
                return a.idSubcategoria < b.idSubcategoria;
            }
            return a.producto.getNombreProducto() < b.producto.getNombreProducto();
        });

    const bool hayProductosParaRevisar = std::any_of(
        inventario.begin(), inventario.end(),
        [](const FilaVenta& fila)
        {
            return productoRequiereRevisionStock(fila.producto);
        });

    auto textoCampo = [](const string& valor, const string& porDefecto)
    {
        return valor.empty() ? porDefecto : valor;
    };

    struct ColumnaTabla
    {
        const char* titulo;
        int deseado;
        int minimo;
    };

    const vector<ColumnaTabla> columnas = {
        {"CODIGO / ID", 12, 11},
        {"EAN", 14, 8},
        {"CATEGORIA", 18, 6},
        {"SUBCATEG.", 20, 6},
        {"PRODUCTO", 30, 10},
        {"MARCA", 14, 5},
        {"VARIANTE", 10, 4},
        {"CARACT.", 14, 6},
        {"ENVASE", 10, 4},
        {"CONTENIDO", 10, 4},
        {"UNIDAD", 6, 4},
        {"PACK", 4, 3},
        {"PRECIO", 10, 7},
        {"MIN", 4, 3},
        {"OBJ", 4, 3},
        {"ACTUAL", 6, 4},
        {"OBSERV.", 14, 5}
    };

    const int espaciosCodigoEan = 3;

    vector<int> anchos;

    auto ajustarColumna = [](const string& valor, int ancho)
    {
        string texto = Consola::recortar(valor, ancho);
        int visible = Consola::largoVisible(texto);
        if (visible < ancho)
        {
            texto.append(ancho - visible, ' ');
        }
        return texto;
    };

    auto construirFila = [&](const vector<string>& valores)
    {
        string fila;
        for (size_t i = 0; i < anchos.size(); i++)
        {
            if (i > 0)
            {
                if (i == 1)
                {
                    fila.append(espaciosCodigoEan, ' ');
                }
                else
                {
                    fila += " ";
                }
            }
            fila += ajustarColumna(valores[i], anchos[i]);
        }
        return fila;
    };

    string separador;
    string lineaTitulos;
    int filasPorPagina = 1;

    string filtroTexto;
    int filtroCategoria = 0;
    int filtroSubcategoria = 0;
    int seleccion = 0;

    auto minusculas = [](string texto)
    {
        for (char& caracter : texto)
        {
            caracter = static_cast<char>(std::tolower(static_cast<unsigned char>(caracter)));
        }
        return texto;
    };

    auto aplicarFiltro = [&]()
    {
        vector<const FilaVenta*> visibles;
        string buscado = minusculas(filtroTexto);

        for (const auto& fila : inventario)
        {
            if (filtroCategoria != 0 && fila.idCategoria != filtroCategoria)
            {
                continue;
            }
            if (filtroSubcategoria != 0 && fila.idSubcategoria != filtroSubcategoria)
            {
                continue;
            }
            if (!buscado.empty())
            {
                string datos = to_string(fila.producto.getIdProducto()) + " " +
                               fila.eanPrincipal + " " +
                               fila.producto.getNombreProducto() + " " +
                               fila.producto.getMarcaProducto() + " " +
                               fila.categoria + " " + fila.subcategoria;
                if (minusculas(datos).find(buscado) == string::npos)
                {
                    continue;
                }
            }
            visibles.push_back(&fila);
        }

        return visibles;
    };

    int notasInventario = 0;
    if (!verPrecios)
    {
        notasInventario++;
    }
    if (hayProductosParaRevisar)
    {
        notasInventario++;
    }

    auto recalcularTabla = [&]()
    {
        anchos.clear();
        int anchoTabla = 0;

        for (const auto& columna : columnas)
        {
            anchos.push_back(columna.deseado);
            anchoTabla += columna.deseado;
        }

        anchoTabla += static_cast<int>(columnas.size()) - 1;
        if (columnas.size() > 1)
        {
            anchoTabla += espaciosCodigoEan - 1;
        }

        const int anchoDisponible = std::max(40, Consola::ancho() - 2);
        while (anchoTabla > anchoDisponible)
        {
            int indice = -1;
            int mayorMargen = 0;
            for (size_t i = 0; i < anchos.size(); i++)
            {
                int margen = anchos[i] - columnas[i].minimo;
                if (margen > mayorMargen)
                {
                    mayorMargen = margen;
                    indice = static_cast<int>(i);
                }
            }
            if (indice < 0)
            {
                break;
            }
            anchos[indice]--;
            anchoTabla--;
        }

        separador.assign(anchoTabla, '-');

        vector<string> titulos;
        for (const auto& columna : columnas)
        {
            titulos.push_back(columna.titulo);
        }
        lineaTitulos = construirFila(titulos);

        int lineasCarrito = resumenCarrito.empty() ? 0 : (1 + static_cast<int>(resumenCarrito.size()));
        filasPorPagina = std::max(1, Consola::alto() - 11 - notasInventario - lineasCarrito);
    };

    recalcularTabla();

    while (true)
    {
        vector<const FilaVenta*> visibles = aplicarFiltro();
        int totalRegistros = static_cast<int>(visibles.size());

        if (totalRegistros == 0)
        {
            seleccion = 0;
        }
        else if (seleccion >= totalRegistros)
        {
            seleccion = totalRegistros - 1;
        }
        if (seleccion < 0)
        {
            seleccion = 0;
        }

        int totalPaginas = std::max(1, (totalRegistros + filasPorPagina - 1) / filasPorPagina);
        int paginaActual = (totalRegistros == 0) ? 0 : (seleccion / filasPorPagina);

        vector<string> partesFiltro;
        if (!filtroTexto.empty())
        {
            partesFiltro.push_back("Texto: " + filtroTexto);
        }
        if (filtroCategoria != 0)
        {
            auto categoria = nombreCategoria.find(filtroCategoria);
            if (categoria != nombreCategoria.end())
            {
                partesFiltro.push_back("Categoria: " + categoria->second);
            }
        }
        if (filtroSubcategoria != 0)
        {
            auto subcategoria = datosSubcategoria.find(filtroSubcategoria);
            if (subcategoria != datosSubcategoria.end())
            {
                partesFiltro.push_back("Subcategoria: " + subcategoria->second.first);
            }
        }

        string filtroInfo = "Sin filtro";
        if (!partesFiltro.empty())
        {
            filtroInfo.clear();
            for (size_t i = 0; i < partesFiltro.size(); i++)
            {
                if (i > 0)
                {
                    filtroInfo += " | ";
                }
                filtroInfo += partesFiltro[i];
            }
        }

        Consola::pantallaTitulo(
            titulo,
            "Pagina " + to_string(paginaActual + 1) + " de " + to_string(totalPaginas) +
            " | Productos: " + to_string(totalRegistros) + " | " + filtroInfo);
        cout << separador << endl;
        cout << lineaTitulos << endl;
        cout << separador << endl;

        int inicio = paginaActual * filasPorPagina;
        int fin = std::min(inicio + filasPorPagina, totalRegistros);

        if (visibles.empty())
        {
            cout << "No hay productos que coincidan con el filtro." << endl;
        }
        else
        {
            for (int i = inicio; i < fin; i++)
            {
                const FilaVenta& fila = *visibles[i];
                const Productos& producto = fila.producto;
                int unidadesPack = producto.getUnidades() > 0 ? producto.getUnidades() : 1;

                string nombreProducto = producto.getNombreProducto();
                if (productoRequiereRevisionStock(producto))
                {
                    nombreProducto = "! " + nombreProducto;
                }

                vector<string> valores = {
                    to_string(producto.getIdProducto()),
                    fila.eanPrincipal.empty() ? "-" : fila.eanPrincipal,
                    fila.categoria,
                    fila.subcategoria,
                    nombreProducto,
                    textoCampo(producto.getMarcaProducto(), "-"),
                    textoCampo(producto.getVariantes(), "-"),
                    textoCampo(producto.getCaracteristicas(), "-"),
                    textoCampo(producto.getEnvase(), "-"),
                    textoCampo(producto.getContenido(), "-"),
                    textoCampo(producto.getUnidad(), "-"),
                    to_string(unidadesPack),
                    verPrecios ? dinero(producto.getPrecio()) : "---",
                    to_string(producto.getStockMinimo()),
                    to_string(producto.getStockObjetivo()),
                    to_string(producto.getStockActual()),
                    textoCampo(producto.getObservacion(), "-")
                };

                if (i == seleccion)
                {
                    Selector::colorResaltado(true);
                    cout << construirFila(valores) << " <" << endl;
                    Selector::colorResaltado(false);
                }
                else
                {
                    cout << construirFila(valores) << endl;
                }
            }
        }

        cout << separador << endl;
        if (!verPrecios)
        {
            cout << " Precios ocultos para su rol." << endl;
        }
        if (hayProductosParaRevisar)
        {
            cout << " ! = producto con stock para revisar." << endl;
        }
        if (!resumenCarrito.empty())
        {
            cout << " Carrito:" << endl;
            for (const auto& linea : resumenCarrito)
            {
                cout << "   " << Consola::recortar(linea, Consola::ancho() - 6) << endl;
            }
        }
        cout << Consola::recortar(
            "[Flechas] Mover | [Enter] Elegir | [B] Buscar | [F] Filtrar | [L] Limpiar | [N/P] Pagina | [0] Terminar",
            Consola::ancho() - 4) << flush;

        int tecla = Selector::leerTecla();

        if (tecla == Selector::TECLA_REDIMENSION)
        {
            recalcularTabla();
            continue;
        }

        if (tecla == 'b' || tecla == 'B' || tecla == '/')
        {
            string busqueda;
            if (!Entrada::leerTextoLibre("Buscar (Enter = todos): ", busqueda, false, ""))
            {
                return false;
            }
            filtroTexto = busqueda;
            seleccion = 0;
            continue;
        }

        if (tecla == 'f' || tecla == 'F')
        {
            vector<pair<int, string>> opcionesCategorias;
            opcionesCategorias.push_back(make_pair(0, "Todas las categorias"));
            for (const auto& categoria : categorias)
            {
                opcionesCategorias.push_back(make_pair(categoria.id, categoria.nombre));
            }

            int categoriaElegida = Selector::elegirOpcion("Filtrar por categoria", opcionesCategorias);
            if (categoriaElegida == Selector::CANCELADO)
            {
                continue;
            }

            int nuevaCategoria = categoriaElegida;
            int nuevaSubcategoria = 0;

            if (nuevaCategoria != 0)
            {
                vector<pair<int, string>> opcionesSubcategorias;
                opcionesSubcategorias.push_back(make_pair(0, "Todas las subcategorias"));
                for (const auto& subcategoria : subcategorias)
                {
                    if (subcategoria.idCategoria == nuevaCategoria)
                    {
                        opcionesSubcategorias.push_back(make_pair(subcategoria.id, subcategoria.nombre));
                    }
                }

                int subcategoriaElegida = Selector::elegirOpcion("Filtrar por subcategoria", opcionesSubcategorias);
                if (subcategoriaElegida == Selector::CANCELADO)
                {
                    continue;
                }
                nuevaSubcategoria = subcategoriaElegida;
            }

            filtroCategoria = nuevaCategoria;
            filtroSubcategoria = nuevaSubcategoria;
            seleccion = 0;
            continue;
        }

        if (tecla == 'l' || tecla == 'L')
        {
            filtroTexto.clear();
            filtroCategoria = 0;
            filtroSubcategoria = 0;
            seleccion = 0;
            continue;
        }

        if (tecla == '0' || tecla == Selector::TECLA_ESCAPE || tecla == Selector::TECLA_FIN)
        {
            return false;
        }

        if (totalRegistros == 0)
        {
            continue;
        }

        if (tecla == Selector::TECLA_ARRIBA)
        {
            seleccion = (seleccion == 0) ? (totalRegistros - 1) : (seleccion - 1);
        }
        else if (tecla == Selector::TECLA_ABAJO)
        {
            seleccion = (seleccion + 1) % totalRegistros;
        }
        else if (tecla == 'p' || tecla == 'P' || tecla == Selector::TECLA_IZQUIERDA || tecla == Selector::TECLA_PGUP)
        {
            if (paginaActual > 0)
            {
                paginaActual--;
            }
            seleccion = paginaActual * filasPorPagina;
        }
        else if (tecla == 'n' || tecla == 'N' || tecla == Selector::TECLA_DERECHA || tecla == Selector::TECLA_PGDOWN)
        {
            if (paginaActual + 1 < totalPaginas)
            {
                paginaActual++;
            }
            seleccion = std::min(paginaActual * filasPorPagina, totalRegistros - 1);
        }
        else if (tecla == Selector::TECLA_ENTER)
        {
            const FilaVenta& fila = *visibles[seleccion];
            productoElegido = fila.producto;
            eanLeido = fila.eanPrincipal.empty() ? "SIN EAN" : fila.eanPrincipal;
            return true;
        }
    }
}

void GestorBaseDatos::venderProductoUnificado()
{
    ClaseUsuarios userComplete = ClaseUsuarios::getUsuarioLogeado();

    if (userComplete.getRolUsuario() != "ADMINISTRADOR" &&
        userComplete.getRolUsuario() != "VENDEDOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para vender:" << endl;
        cout << "Usuario: " << userComplete.getNombreUsuario() << endl;
        cout << "Su rol de " << userComplete.getRolUsuario() << " no esta autorizado." << endl;
        cout << "================================" << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    struct ItemCarrito
    {
        Productos producto;
        int cantidad;
        double subtotal;
        string eanLeido;
    };

    vector<ItemCarrito> carrito;

    auto redondear = [](double importe)
    {
        return std::llround(importe * 100.0) / 100.0;
    };

    auto agregarProductoAlCarrito = [&](const Productos& producto, const string& eanLeido) -> bool
    {
        int yaEnCarrito = 0;
        for (auto& item : carrito)
        {
            if (item.producto.getIdProducto() == producto.getIdProducto())
            {
                yaEnCarrito += item.cantidad;
            }
        }

        int disponible = producto.getStockActual() - yaEnCarrito;

        cout << endl;
        cout << "Producto: " << producto.getNombreProducto() << endl;
        cout << "Precio: $" << dinero(producto.getPrecio()) << endl;
        cout << "Stock disponible: " << disponible << " unidades." << endl;

        int cantidad = 0;
        if (!Entrada::leerEntero("Cantidad a agregar (0 para cancelar): ", cantidad, 0, 1000000000))
        {
            return false;
        }

        if (cantidad == 0)
        {
            return false;
        }

        if (cantidad > disponible)
        {
            cout << "ATENCION: la cantidad supera el stock disponible." << endl;
            cout << "La venta dejara stock negativo y el producto quedara marcado para revision." << endl;
        }

        bool encontrado = false;
        for (auto& item : carrito)
        {
            if (item.producto.getIdProducto() == producto.getIdProducto())
            {
                item.cantidad += cantidad;
                item.producto = producto;
                item.subtotal = redondear(item.producto.getPrecio() * item.cantidad);
                item.eanLeido = eanLeido;
                encontrado = true;
                break;
            }
        }

        if (!encontrado)
        {
            ItemCarrito item;
            item.producto = producto;
            item.cantidad = cantidad;
            item.subtotal = redondear(producto.getPrecio() * cantidad);
            item.eanLeido = eanLeido;
            carrito.push_back(item);
        }

        int unidades = 0;
        double total = 0.0;
        for (auto& item : carrito)
        {
            unidades += item.cantidad;
            total += item.subtotal;
        }

        cout << "Producto agregado al carrito." << endl;
        cout << "Carrito: " << unidades << " unidad(es). Total: $" << dinero(total) << endl;
        return true;
    };

    auto lineasCarrito = [&]() -> vector<string>
    {
        vector<string> lineas;
        for (auto& item : carrito)
        {
            lineas.push_back(item.producto.getNombreProducto() + ": x cantidad: " + to_string(item.cantidad));
        }
        return lineas;
    };

    while (true)
    {
        Productos producto;
        string eanLeido;
        vector<string> resumenCarrito = lineasCarrito();
        if (!elegirProductoDeInventario("VENTA UNIFICADA - SELECCIONAR PRODUCTOS", resumenCarrito, producto, eanLeido))
        {
            break;
        }

        if (agregarProductoAlCarrito(producto, eanLeido))
        {
            Consola::pausa();
        }
    }

    if (carrito.empty())
    {
        cout << "Venta cancelada: no se seleccionaron productos." << endl;
        Consola::pausa();
        return;
    }

    while (true)
    {
        double totalCarrito = 0.0;
        ostringstream resumen;
        resumen << "Venta unificada" << "\n";

        for (size_t i = 0; i < carrito.size(); i++)
        {
            resumen << " " << (i + 1) << ") " << carrito[i].producto.getNombreProducto()
                    << ": x cantidad: " << carrito[i].cantidad
                    << " | Subtotal: $" << dinero(carrito[i].subtotal) << "\n";
            totalCarrito += carrito[i].subtotal;
        }
        resumen << " TOTAL: $" << dinero(totalCarrito);

        int opcion = Selector::elegirOpcion(resumen.str(),
        {
            {1, "Cobrar y confirmar"},
            {2, "Quitar producto"},
            {0, "Cancelar venta"}
        });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            cout << "Venta cancelada." << endl;
            Consola::pausa();
            return;
        }

        if (opcion == 2)
        {
            vector<pair<int, string>> opciones;
            for (size_t i = 0; i < carrito.size(); i++)
            {
                ostringstream texto;
                texto << carrito[i].producto.getNombreProducto()
                      << ": x cantidad: " << carrito[i].cantidad
                      << " | Subtotal: $" << dinero(carrito[i].subtotal);
                opciones.push_back(make_pair((int)i + 1, texto.str()));
            }

            int elegido = Selector::elegirDeLista(
                "Quitar producto del carrito",
                opciones);
            if (elegido == Selector::CANCELADO)
            {
                continue;
            }

            carrito.erase(carrito.begin() + (elegido - 1));
            cout << "Producto quitado del carrito." << endl;
            Consola::pausa();

            if (carrito.empty())
            {
                cout << "El carrito quedo vacio. Venta cancelada." << endl;
                Consola::pausa();
                return;
            }
            continue;
        }

        if (opcion == 1)
        {
            Selector::pantallaSeccion("COBRAR VENTA", "Revise el total y registre los pagos");

            if (carrito.empty())
            {
                cout << "El carrito esta vacio." << endl;
                Consola::pausa();
                continue;
            }

            bool productoFaltante = false;
            bool dejaraStockNegativo = false;
            for (auto& item : carrito)
            {
                auto actuales = storage.get_all<Productos>(
                    where(c(&Productos::getIdProducto) == item.producto.getIdProducto()));

                if (actuales.empty())
                {
                    cout << "El producto " << item.producto.getNombreProducto() << " ya no existe." << endl;
                    productoFaltante = true;
                    continue;
                }

                Productos actual = actuales.front();
                if (actual.getStockActual() < item.cantidad)
                {
                    cout << "ATENCION: " << actual.getNombreProducto()
                         << " tiene stock " << actual.getStockActual()
                         << " y se venden " << item.cantidad << "." << endl;
                    dejaraStockNegativo = true;
                }
            }

            if (productoFaltante)
            {
                Consola::pausa();
                continue;
            }

            if (dejaraStockNegativo)
            {
                cout << "La venta dejara stock negativo. Los productos afectados quedaran marcados para revision." << endl;
            }

            long long totalCentavos = 0;
            for (auto& item : carrito)
            {
                totalCentavos += std::llround(item.subtotal * 100.0);
            }
            double total = totalCentavos / 100.0;

            cout << endl;
            cout << " Detalle de la venta:" << endl;
            int unidadesCobro = 0;
            for (auto& item : carrito)
            {
                cout << "   " << item.producto.getNombreProducto()
                     << ": x cantidad: " << item.cantidad
                     << " | Precio: $" << dinero(item.producto.getPrecio())
                     << " | Subtotal: $" << dinero(item.subtotal) << endl;
                unidadesCobro += item.cantidad;
            }
            cout << " Productos: " << carrito.size() << " | Unidades: " << unidadesCobro << endl;
            cout << " TOTAL: $" << dinero(total) << endl;

            auto listaSistema = storage.get_all<ListasDeSistema>();

            vector<string> mediosDePago;
            if (!listaSistema.empty())
            {
                mediosDePago = separarLista(listaSistema.front().getMediodePago());
            }
            if (mediosDePago.empty())
            {
                mediosDePago = {"EFECTIVO", "TRANSFERENCIA", "DEBITO", "CREDITO", "QR"};
            }

            auto elegirMedioDePago = [&](double totalVenta, double falta) -> string
            {
                if (mediosDePago.size() == 1)
                {
                    return mediosDePago.front();
                }

                vector<pair<int, string>> opcionesMedio;
                for (size_t i = 0; i < mediosDePago.size(); i++)
                {
                    opcionesMedio.push_back(make_pair((int)i + 1, mediosDePago[i]));
                }

                ostringstream tituloMedio;
                tituloMedio << "COBRAR VENTA - Medio de pago";
                for (auto& item : carrito)
                {
                    tituloMedio << "\n " << item.producto.getNombreProducto()
                                << ": x cantidad: " << item.cantidad
                                << " | Subtotal: $" << dinero(item.subtotal);
                }
                tituloMedio << "\n Total a pagar: $" << dinero(totalVenta)
                            << " | Falta: $" << dinero(falta);

                int medioElegido = Selector::elegirOpcion(tituloMedio.str(), opcionesMedio);
                if (medioElegido >= 1 && medioElegido <= (int)mediosDePago.size())
                {
                    return mediosDePago[medioElegido - 1];
                }
                return "";
            };

            vector<PagosVenta> pagos;
            long long pagadoCentavos = 0;
            bool cobroCancelado = false;

            while (pagadoCentavos < totalCentavos)
            {
                long long faltaCentavos = totalCentavos - pagadoCentavos;

                cout << endl;
                cout << "Total de la venta : $" << dinero(total) << endl;
                cout << "Pagado            : $" << dinero(pagadoCentavos / 100.0) << endl;
                cout << "Falta             : $" << dinero(faltaCentavos / 100.0) << endl;

                string medioDePago = elegirMedioDePago(total, faltaCentavos / 100.0);
                if (medioDePago.empty())
                {
                    cobroCancelado = true;
                    break;
                }

                bool pagoValido = false;
                while (!pagoValido)
                {
                    double importe = 0.0;
                    bool esEfectivo = (medioDePago == "EFECTIVO");
                    double maxImporte = esEfectivo ? 1000000000.0 : (faltaCentavos / 100.0);

                    string mensajeImporte = "Importe del pago (Total: $" + dinero(total)
                                          + " | Falta: $" + dinero(faltaCentavos / 100.0)
                                          + ") (0 para volver al carrito): $";
                    if (!Entrada::leerDecimal(mensajeImporte, importe, 0.0, maxImporte))
                    {
                        cobroCancelado = true;
                        break;
                    }

                    long long importeCentavos = std::llround(importe * 100.0);

                    if (importeCentavos == 0)
                    {
                        cobroCancelado = true;
                        break;
                    }

                    PagosVenta pago;
                    pago.setMediodePago(medioDePago);
                    pago.setSubtotal(importeCentavos / 100.0);
                    pagos.push_back(pago);
                    pagadoCentavos += importeCentavos;
                    pagoValido = true;
                }

                if (cobroCancelado)
                {
                    break;
                }
            }

            if (cobroCancelado)
            {
                cout << "Cobro cancelado. Volviendo al carrito." << endl;
                Consola::pausa();
                continue;
            }

            Ventas venta;
            venta.ingresarFechaHoraActual();
            venta.setVendedor(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario());
            venta.setTotalVenta(total);
            venta.setTotalPagado(pagadoCentavos / 100.0);
            venta.setDiferenciaPago((pagadoCentavos - totalCentavos) / 100.0);
            venta.setEstadoVenta(true);
            venta.setTipoMovimiento("VENTA");

            int idVentaGuardada = 0;

            try
            {
                storage.transaction([&]() mutable {

                    VentaORM ventaORM;
                    ventaORM.fechaHora = venta.getFechaHoraSQL();
                    ventaORM.vendedor = venta.getVendedor();
                    ventaORM.totalVenta = venta.getTotalVenta();
                    ventaORM.totalPagado = venta.getTotalPagado();
                    ventaORM.diferenciaPago = venta.getDiferenciaPago();
                    ventaORM.estadoVenta = "CONFIRMADA";
                    ventaORM.tipoMovimiento = "VENTA";

                    idVentaGuardada = storage.insert(ventaORM);
                    venta.setIdVenta(idVentaGuardada);

                    for (auto& item : carrito)
                    {
                        DetalleVenta detalle;
                        detalle.setIdDetalle(0);
                        detalle.setIdVenta(idVentaGuardada);
                        detalle.setCodigoInterno(to_string(item.producto.getIdProducto()));
                        detalle.setEanD(item.eanLeido);
                        detalle.setProductoSnapshot(item.producto.getNombreProducto());
                        detalle.setPrecio(item.producto.getPrecio());
                        detalle.setCantidadP(item.cantidad);
                        detalle.setSubTotal(item.subtotal);
                        storage.insert(detalle);

                        MovimientoStock movimiento = armarMovimiento(
                            venta.getFechaHoraSQL(),
                            item.producto,
                            item.eanLeido,
                            "VENTA",
                            "",
                            item.cantidad,
                            -item.cantidad,
                            venta.getVendedor(),
                            "VENTA N° " + to_string(idVentaGuardada));
                        storage.insert(movimiento);
                    }

                    for (auto& pago : pagos)
                    {
                        pago.setIdVTA(idVentaGuardada);
                        storage.insert(pago);
                    }

                    return true;
                });
            }
            catch (const exception& e)
            {
                cout << "ERROR al guardar la venta: " << e.what() << endl;
                Consola::pausa();
                continue;
            }

            for (auto& item : carrito)
            {
                auto actuales = storage.get_all<Productos>(
                    where(c(&Productos::getIdProducto) == item.producto.getIdProducto()));
                if (!actuales.empty() && actuales.front().getStockActual() < 0)
                {
                    Productos actual = actuales.front();
                    actual.setRevisarStock(true);
                    storage.update(actual);
                }
            }

            Selector::pantallaSeccion("TICKET DE VENTA", "Revise el detalle de la venta");
            cout << " ID de venta : " << idVentaGuardada << endl;
            cout << " Fecha    : " << venta.getFechaFormateada() << "  Hora: " << venta.getHoraFormateada() << endl;
            cout << " Vendedor : " << venta.getVendedor() << endl;
            cout << " -------------------------------------------------------" << endl;

            for (auto& item : carrito)
            {
                cout << " Producto : " << item.producto.getNombreProducto() << endl;
                cout << " EAN      : " << item.eanLeido << endl;
                cout << " Cantidad : " << item.cantidad << endl;
                cout << " Precio   : $" << dinero(item.producto.getPrecio()) << endl;
                cout << " Subtotal : $" << dinero(item.subtotal) << endl;
                cout << " -------------------------------------------------------" << endl;
            }

            cout << " TOTAL    : $" << dinero(total) << endl;
            cout << " Pagado   : $" << dinero(venta.getTotalPagado()) << endl;
            if (venta.getDiferenciaPago() > 0.0)
            {
                cout << " Diferencia de pago: $" << dinero(venta.getDiferenciaPago()) << " (vuelto)" << endl;
            }
            else if (venta.getDiferenciaPago() < 0.0)
            {
                cout << " Diferencia de pago: $" << dinero(-venta.getDiferenciaPago()) << " (falta)" << endl;
            }
            else
            {
                cout << " Diferencia de pago: $0.00 (pago exacto)" << endl;
            }
            cout << " Estado   : CONFIRMADA" << endl;
            cout << " Movimiento: VENTA" << endl;
            cout << " Pagos:" << endl;
            for (auto& pago : pagos)
            {
                cout << "   " << pago.getMediodePago() << ": $" << dinero(pago.getSubtotal()) << endl;
            }

            cout << " Stock restante:" << endl;
            for (auto& item : carrito)
            {
                auto actual = storage.get<Productos>(item.producto.getIdProducto());
                cout << "   " << actual.getNombreProducto() << ": " << actual.getStockActual() << " unidades" << endl;
            }
            cout << "=======================================================" << endl;

            if (userComplete.getRolUsuario() == "ADMINISTRADOR")
            {
                if (Selector::confirmar("¿Desea anular la venta?"))
                {
                    vector<string> motivos;
                    if (!listaSistema.empty())
                    {
                        motivos = separarLista(listaSistema.front().getmotivoCorreccion());
                    }
                    if (motivos.empty())
                    {
                        motivos = {"ROTURA", "VENCIMIENTO", "DIFERENCIA DE INVENTARIO",
                                   "ERROR DE CARGA", "PÉRDIDA / ROBO", "OTRO"};
                    }

                    vector<pair<int, string>> opcionesMotivo;
                    for (size_t i = 0; i < motivos.size(); i++)
                    {
                        opcionesMotivo.push_back(make_pair((int)i + 1, motivos[i]));
                    }

                    string motivo = "OTRO";
                    int motivoElegido = Selector::elegirOpcion("Motivo de anulacion", opcionesMotivo);
                    if (motivoElegido >= 1 && motivoElegido <= (int)motivos.size())
                    {
                        motivo = motivos[motivoElegido - 1];
                    }

                    venta.anular(userComplete.getNombreUsuario() + " " + userComplete.getApellidoUsuario(), motivo);

                    int movimientosAnulacion = 0;
                    try
                    {
                        storage.transaction([&]() mutable {

                            VentaORM ventaAnuladaORM = storage.get<VentaORM>(idVentaGuardada);
                            ventaAnuladaORM.estadoVenta = "ANULADA";
                            ventaAnuladaORM.tipoMovimiento = "ANULACIÓN VENTA";
                            ventaAnuladaORM.anuladaPor = venta.getAnuladaPor();
                            ventaAnuladaORM.fechaHoraAnulacion = venta.getFechaHoraAnulacion();
                            ventaAnuladaORM.motivoAnulacion = venta.getMotivoAnulacion();
                            ventaAnuladaORM.observacion = venta.getObservacion();
                            storage.update(ventaAnuladaORM);

                            for (auto& item : carrito)
                            {
                                MovimientoStock movimiento = armarMovimiento(
                                    venta.getFechaHoraAnulacion(),
                                    item.producto,
                                    item.eanLeido,
                                    "ANULACIÓN VENTA",
                                    motivo,
                                    item.cantidad,
                                    item.cantidad,
                                    venta.getAnuladaPor(),
                                    "ANULACIÓN VENTA N° " + to_string(idVentaGuardada));
                                storage.insert(movimiento);
                                movimientosAnulacion++;

                                Productos actualAnulado = storage.get<Productos>(item.producto.getIdProducto());
                                if (actualAnulado.getStockActual() >= 0 && actualAnulado.getRevisarStock())
                                {
                                    actualAnulado.setRevisarStock(false);
                                    storage.update(actualAnulado);
                                }
                            }

                            return true;
                        });
                    }
                    catch (const exception& e)
                    {
                        cout << "ERROR al anular la venta: " << e.what() << endl;
                        Consola::pausa();
                    }

                    cout << endl << " ID de venta " << idVentaGuardada << " anulada. Motivo: " << motivo << endl;
                    cout << " Movimientos de anulacion: " << movimientosAnulacion << endl;
                    cout << " Stock restante:" << endl;
                    for (auto& item : carrito)
                    {
                        auto actual = storage.get<Productos>(item.producto.getIdProducto());
                        cout << "   " << actual.getNombreProducto() << ": " << actual.getStockActual() << " unidades" << endl;
                    }
                    Consola::pausa();
                }
            }

            Consola::pausa();
            return;
        }
    }
}

void GestorBaseDatos::eliminarProducto()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede eliminar productos." << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    Selector::pantallaSeccion("ELIMINAR PRODUCTO", "Elija el producto a eliminar");

    Productos producto;
    string eanLeido;
    if (!elegirProductoOperacion("Eliminar producto", producto, eanLeido, false))
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return;
    }

    auto eanes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getIdProductoorigen) == producto.getIdProducto()));

    cout << endl;
    cout << " Producto      : " << producto.getNombreProducto() << endl;
    cout << " ID de producto: " << producto.getIdProducto() << endl;
    cout << " EAN           : " << eanLeido << endl;
    cout << " Stock actual  : " << producto.getStockActual() << endl;
    cout << " EAN asociados : " << eanes.size() << endl;

    if (producto.getStockActual() != 0)
    {
        cout << endl << "No se puede eliminar: el stock debe estar en 0." << endl;
        cout << "Stock actual: " << producto.getStockActual() << " unidades." << endl;
        Consola::pausa();
        return;
    }

    if (!Selector::confirmar("¿Eliminar definitivamente el producto y sus relaciones EAN?"))
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return;
    }

    try
    {
        storage.transaction([&]() mutable {

            for (auto& ean : eanes)
            {
                storage.remove<EanProductos>(ean.getIdEanProduct());
            }

            storage.remove<Productos>(producto.getIdProducto());
            return true;
        });
    }
    catch (const exception& e)
    {
        cout << "ERROR al eliminar el producto: " << e.what() << endl;
        Consola::pausa();
        return;
    }

    cout << endl << "Producto eliminado correctamente." << endl;
    cout << "Se eliminaron " << eanes.size() << " relacion(es) EAN activas." << endl;
    cout << "El historial de ventas, movimientos y correcciones se conserva." << endl;
    Consola::pausa();
}

void GestorBaseDatos::mostrarUltimaVenta()
{
    auto storage = crearStorageAlmacen();

    auto ventas = storage.get_all<VentaORM>(order_by(&VentaORM::idVenta));
    if (ventas.empty())
    {
        cout << endl << "[!] No hay ventas registradas en la base de datos." << endl;
        Consola::pausa();
        return;
    }

    mostrarVentaPorId(ventas.back().idVenta, "ULTIMA VENTA REGISTRADA");
}

void GestorBaseDatos::mostrarVentaPorId(int idVenta, const string& titulo, bool permitirAnulacion)
{
    auto storage = crearStorageAlmacen();

    auto ventas = storage.get_all<VentaORM>(
        where(c(&VentaORM::idVenta) == idVenta));
    if (ventas.empty())
    {
        cout << endl << "[!] No existe la venta con ID " << idVenta << "." << endl;
        Consola::pausa();
        return;
    }

    VentaORM venta = ventas.front();

    auto detalles = storage.get_all<DetalleVenta>(
        where(c(&DetalleVenta::getIdVenta) == idVenta),
        order_by(&DetalleVenta::getIdDetalle));

    auto pagos = storage.get_all<PagosVenta>(
        where(c(&PagosVenta::getIdVTA) == idVenta),
        order_by(&PagosVenta::getIdPago));

    Consola::pantallaTitulo(titulo);
    cout << " ID de venta : " << venta.idVenta << endl;
    cout << " Fecha     : " << venta.fechaHora << endl;
    cout << " Vendedor  : " << venta.vendedor << endl;
    cout << " Estado    : " << venta.estadoVenta << endl;
    cout << " Movimiento: " << venta.tipoMovimiento << endl;
    cout << " ---------------------------------------------------------" << endl;

    if (detalles.empty())
    {
        cout << " (Sin detalle registrado)" << endl;
    }
    else
    {
        for (auto& det : detalles)
        {
            cout << " ID de producto : " << det.getCodigoInterno() << endl;
            cout << " EAN leido      : " << det.getEanD() << endl;
            cout << " Producto       : " << det.getProductoSnapshot() << endl;
            cout << " Precio         : $" << dinero(det.getPrecio()) << endl;
            cout << " Cantidad       : " << det.getCantidadP() << endl;
            cout << " Subtotal       : $" << dinero(det.getSubTotal()) << endl;
            cout << " ......................................................." << endl;
        }
    }

    cout << " TOTAL     : $" << dinero(venta.totalVenta) << endl;
    cout << " Pagado    : $" << dinero(venta.totalPagado) << endl;
    if (venta.diferenciaPago > 0.0)
    {
        cout << " Diferencia: $" << dinero(venta.diferenciaPago) << " (vuelto)" << endl;
    }
    else if (venta.diferenciaPago < 0.0)
    {
        cout << " Diferencia: $" << dinero(-venta.diferenciaPago) << " (falta)" << endl;
    }
    else
    {
        cout << " Diferencia: $0.00 (pago exacto)" << endl;
    }

    cout << " ---------------------------------------------------------" << endl;
    if (pagos.empty())
    {
        cout << " (Sin pagos registrados)" << endl;
    }
    else
    {
        cout << " Pagos:" << endl;
        double sumaPagos = 0.0;
        for (auto& pago : pagos)
        {
            cout << "   " << pago.getMediodePago() << ": $" << dinero(pago.getSubtotal()) << endl;
            sumaPagos += pago.getSubtotal();
        }
        cout << "   Suma de pagos: $" << dinero(sumaPagos) << endl;
    }

    if (venta.estadoVenta != "CONFIRMADA")
    {
        cout << " ------- Datos de anulacion -------" << endl;
        cout << " Anulada por : " << venta.anuladaPor << endl;
        cout << " Fecha/hora  : " << venta.fechaHoraAnulacion << endl;
        cout << " Motivo      : " << venta.motivoAnulacion << endl;
    }

    cout << " Observacion : " << venta.observacion << endl;
    cout << "============================================================" << endl;
    Consola::pausa();

    if (permitirAnulacion && venta.estadoVenta == "CONFIRMADA")
    {
        ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
        if (usuarioActual.getRolUsuario() == "ADMINISTRADOR")
        {
            if (Selector::confirmar("¿Desea anular esta venta?"))
            {
                anularVentaDesdeHistorial(idVenta);
            }
        }
    }
}

void GestorBaseDatos::historialVentas()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR" &&
        usuarioActual.getRolUsuario() != "VENDEDOR")
    {
        cout << "Solo un ADMINISTRADOR o VENDEDOR puede ver el historial de ventas." << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();
    auto ventas = storage.get_all<VentaORM>(order_by(&VentaORM::idVenta));
    if (ventas.empty())
    {
        cout << endl << "[!] No hay ventas registradas en la base de datos." << endl;
        Consola::pausa();
        return;
    }

    while (true)
    {
        /// Se reconstruye la lista en cada vuelta para reflejar una anulacion
        /// recien hecha sin tener que salir y volver a entrar al historial.
        auto ventasActuales = storage.get_all<VentaORM>(order_by(&VentaORM::idVenta));
        vector<pair<int, string>> listaVentas;
        for (auto it = ventasActuales.rbegin(); it != ventasActuales.rend(); ++it)
        {
            ostringstream texto;
            texto << it->fechaHora
                  << " | " << it->vendedor
                  << " | Total: $" << dinero(it->totalVenta)
                  << " | " << it->estadoVenta;
            if (it->estadoVenta != "CONFIRMADA" && !it->motivoAnulacion.empty())
            {
                texto << " (" << it->motivoAnulacion << ")";
            }
            listaVentas.push_back(make_pair(it->idVenta, texto.str()));
        }

        int idVenta = Selector::elegirDeLista(
            "Historial de ventas - Elegir una venta",
            listaVentas);

        if (idVenta == Selector::CANCELADO)
        {
            break;
        }

        mostrarVentaPorId(idVenta, "DETALLE DE VENTA", true);
    }
}

bool GestorBaseDatos::anularVentaDesdeHistorial(int idVenta)
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede anular ventas." << endl;
        Consola::pausa();
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto ventas = storage.get_all<VentaORM>(
        where(c(&VentaORM::idVenta) == idVenta));
    if (ventas.empty())
    {
        cout << "No existe la venta con ID " << idVenta << "." << endl;
        Consola::pausa();
        return false;
    }

    if (ventas.front().estadoVenta != "CONFIRMADA")
    {
        cout << "La venta con ID " << idVenta << " ya esta " << ventas.front().estadoVenta << "." << endl;
        Consola::pausa();
        return false;
    }

    auto listaSistema = storage.get_all<ListasDeSistema>();
    vector<string> motivos;
    if (!listaSistema.empty())
    {
        motivos = separarLista(listaSistema.front().getmotivoCorreccion());
    }
    if (motivos.empty())
    {
        motivos = {"ROTURA", "VENCIMIENTO", "DIFERENCIA DE INVENTARIO",
                   "ERROR DE CARGA", "PÉRDIDA / ROBO", "OTRO"};
    }

    vector<pair<int, string>> opcionesMotivo;
    for (size_t i = 0; i < motivos.size(); i++)
    {
        opcionesMotivo.push_back(make_pair(static_cast<int>(i) + 1, motivos[i]));
    }

    int motivoElegido = Selector::elegirOpcion("Anular venta - Motivo", opcionesMotivo);
    if (motivoElegido == Selector::CANCELADO)
    {
        cout << "Anulacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    string motivo = "OTRO";
    if (motivoElegido >= 1 && motivoElegido <= static_cast<int>(motivos.size()))
    {
        motivo = motivos[motivoElegido - 1];
    }

    string observacion;
    if (!Entrada::leerTextoLibre("Observacion (Enter = sin observacion): ", observacion, false, ""))
    {
        cout << "Anulacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    if (!Selector::confirmar("¿Confirmar anulacion de la venta con ID " + to_string(idVenta) + "?"))
    {
        cout << "Anulacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    bool anulada = anularVentaConfirmada(idVenta, motivo, observacion);
    Consola::pausa();
    return anulada;
}

bool GestorBaseDatos::anularVentaConfirmada(int idVenta, const string& motivo,const string& observacion)
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede anular ventas." << endl;
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto ventas = storage.get_all<VentaORM>(
        where(c(&VentaORM::idVenta) == idVenta));
    if (ventas.empty())
    {
        cout << "No existe la venta con ID " << idVenta << "." << endl;
        return false;
    }

    if (ventas.front().estadoVenta != "CONFIRMADA")
    {
        cout << "La venta con ID " << idVenta << " ya esta " << ventas.front().estadoVenta << "." << endl;
        return false;
    }

    auto detalles = storage.get_all<DetalleVenta>(
        where(c(&DetalleVenta::getIdVenta) == idVenta),
        order_by(&DetalleVenta::getIdDetalle));
    if (detalles.empty())
    {
        cout << "No se puede anular la venta con ID " << idVenta << ": no tiene detalle." << endl;
        return false;
    }

    struct LineaAnulacion
    {
        Productos producto;
        DetalleVenta detalle;
    };

    vector<LineaAnulacion> lineas;
    for (auto& detalle : detalles)
    {
        int idProducto = 0;
        if (!Entrada::parseEntero(detalle.getCodigoInterno(), idProducto) || idProducto <= 0)
        {
            cout << "No se puede anular: el detalle con ID " << detalle.getIdDetalle()
                 << " no tiene un ID de producto valido." << endl;
            return false;
        }

        if (detalle.getCantidadP() <= 0)
        {
            cout << "No se puede anular: el detalle con ID " << detalle.getIdDetalle()
                 << " no tiene una cantidad valida." << endl;
            return false;
        }

        auto productos = storage.get_all<Productos>(
            where(c(&Productos::getIdProducto) == idProducto));
        if (productos.empty())
        {
            cout << "No se puede anular: el producto " << detalle.getProductoSnapshot()
                 << " (ID de producto " << idProducto << ") ya no existe." << endl;
            return false;
        }

        LineaAnulacion linea;
        linea.producto = productos.front();
        linea.detalle = detalle;
        lineas.push_back(linea);
    }

    auto listaSistema = storage.get_all<ListasDeSistema>();
    string tipoAnulacion = "ANULACIÓN VENTA";
    if (!listaSistema.empty())
    {
        for (auto& tipo : separarLista(listaSistema.front().getTipoMovimiento()))
        {
            if (tipo == "ANULACIÓN VENTA")
            {
                tipoAnulacion = tipo;
                break;
            }
        }
    }

    string motivoFinal = motivo.empty() ? "OTRO" : motivo;
    string usuarioNombre = usuarioActual.getNombreUsuario() + " " + usuarioActual.getApellidoUsuario();
    string fechaAnulacion = fechaHoraActual();

    try
    {
        storage.transaction([&]() mutable {

            VentaORM venta = storage.get<VentaORM>(idVenta);
            if (venta.estadoVenta != "CONFIRMADA")
            {
                throw runtime_error("La venta ya no esta confirmada.");
            }

            venta.estadoVenta = "ANULADA";
            venta.tipoMovimiento = tipoAnulacion;
            venta.anuladaPor = usuarioNombre;
            venta.fechaHoraAnulacion = fechaAnulacion;
            venta.motivoAnulacion = motivoFinal;
            venta.observacion = observacion;
            storage.update(venta);

            for (auto& linea : lineas)
            {
                Productos actual = storage.get<Productos>(linea.producto.getIdProducto());
                actual.setStockActual(actual.getStockActual() + linea.detalle.getCantidadP());
                storage.update(actual);

                MovimientoStock movimiento = armarMovimiento(
                    fechaAnulacion,
                    actual,
                    linea.detalle.getEanD(),
                    tipoAnulacion,
                    motivoFinal,
                    linea.detalle.getCantidadP(),
                    linea.detalle.getCantidadP(),
                    usuarioNombre,
                    "ANULACIÓN VENTA N° " + to_string(idVenta));
                storage.insert(movimiento);
            }

            return true;
        });
    }
    catch (const exception& e)
    {
        cout << "ERROR al anular la venta: " << e.what() << endl;
        return false;
    }

    cout << endl << "=======================================================" << endl;
    cout << " ID de venta " << idVenta << " anulada." << endl;
    cout << " Motivo    : " << motivoFinal << endl;
    cout << " Anulada por: " << usuarioNombre << endl;
    cout << " Movimientos: " << lineas.size() << " linea(s) repuesta(s)." << endl;
    for (auto& linea : lineas)
    {
        Productos actual = storage.get<Productos>(linea.producto.getIdProducto());
        if (actual.getRevisarStock() && actual.getStockActual() >= 0)
        {
            actual.setRevisarStock(false);
            storage.update(actual);
        }
        cout << " " << actual.getNombreProducto()
             << ": stock " << actual.getStockActual() << endl;
    }
    cout << "=======================================================" << endl;
    return true;
}

void GestorBaseDatos::mostrarUltimoDetalle()
{
    auto storage = crearStorageAlmacen();

    auto detalles = storage.get_all<DetalleVenta>(order_by(&DetalleVenta::getIdDetalle));
    if (detalles.empty())
    {
        cout << endl << "[!] No hay detalles de venta registrados en la base de datos." << endl;
        Consola::pausa();
        return;
    }

    DetalleVenta ultimo = detalles.back();

    Consola::pantallaTitulo("ULTIMO DETALLE DE VENTA");
    cout << " ID de detalle : " << ultimo.getIdDetalle() << endl;
    cout << " ID de venta   : " << ultimo.getIdVenta() << endl;
    cout << " ---------------------------------------------------------" << endl;
    cout << " ID de producto : " << ultimo.getCodigoInterno() << endl;
    cout << " EAN            : " << ultimo.getEanD() << endl;
    cout << " Producto       : " << ultimo.getProductoSnapshot() << endl;
    cout << " Cantidad       : " << ultimo.getCantidadP() << endl;
    cout << " Precio         : $" << dinero(ultimo.getPrecio()) << endl;
    cout << " Subtotal       : $" << dinero(ultimo.getSubTotal()) << endl;
    cout << "============================================================" << endl;

    Consola::pausa();
}

void GestorBaseDatos::mostrarUltimoPago()
{
    auto storage = crearStorageAlmacen();

    auto pagos = storage.get_all<PagosVenta>(order_by(&PagosVenta::getIdPago));
    if (pagos.empty())
    {
        cout << endl << "[!] No hay pagos de venta registrados en la base de datos." << endl;
        Consola::pausa();
        return;
    }

    PagosVenta ultimo = pagos.back();

    Consola::pantallaTitulo("ULTIMO PAGO DE VENTA");
    ultimo.pagoVTAgenerado();
    cout << "============================================================" << endl;

    Consola::pausa();
}

void GestorBaseDatos::MovimientosStock()
{
    
    auto storage = crearStorageAlmacen();
    const bool verPrecios = usuarioPuedeVerPrecios();

    auto todosLosMovimientos = storage.get_all<MovimientoStock>(
        multi_order_by(order_by(&MovimientoStock::getFechaHora),
                       order_by(&MovimientoStock::getIdMovimiento)));

    vector<MovimientoStock> movimientos;
    for (auto& mov : todosLosMovimientos)
    {
        if (mov.getMotivo() == "SALDO INICIAL" && mov.getUsuario() == "MIGRACION")
        {
            continue;
        }
        movimientos.push_back(mov);
    }

    if (movimientos.empty())
    {
        cout << endl << "[!] No hay movimientos de stock registrados." << endl;
        Consola::pausa();
        return;
    }

    const int ultimos = 30;
    int inicio = (int)movimientos.size() - ultimos;
    if (inicio < 0)
    {
        inicio = 0;
    }

    Consola::pantallaTitulo(
        "MOVIMIENTOS DE STOCK",
        "No se muestran los saldos iniciales de migracion");
    for (int i = inicio; i < (int)movimientos.size(); i++)
    {
        MovimientoStock &mov = movimientos[i];
        cout << " ID de movimiento: " << mov.getIdMovimiento() << endl;
        cout << " Fecha     : " << mov.getFechaHora() << endl;
        cout << " Tipo      : " << mov.getTipoMovimiento() << endl;
        cout << " -----------------------------------------------------------" << endl;
        cout << " Producto  : " << mov.getProducto() << endl;
        cout << " EAN       : " << mov.getEanLeido() << endl;
        cout << " ID de producto : " << mov.getCodigoInterno() << endl;
        if (!mov.getMotivo().empty())
        {
            cout << " Motivo    : " << mov.getMotivo() << endl;
        }
        cout << " Cantidad  : " << mov.getCantidad() << endl;
        cout << " Impacto   : " << (mov.getImpactoStock() > 0 ? "+" : "") << mov.getImpactoStock() << endl;
        cout << " Usuario   : " << mov.getUsuario() << endl;
        string referencia = mov.getReferencia();
        if (!verPrecios)
        {
            referencia = referenciaSinImportes(referencia);
        }
        cout << " Referencia: " << referencia << endl;
        cout << " -----------------------------------------------------------" << endl;
    }
    cout << "============================================================" << endl;

    Consola::pausa();
}

bool GestorBaseDatos::consultarStock()
{
    auto abrirAlmacen = crearStorageAlmacen();

    auto cantidad = abrirAlmacen.count<Productos>(
        where(c(&Productos::getStockActual) <= &Productos::getStockMinimo));
        

    return cantidad > 0;
}

bool GestorBaseDatos::generarCompraDehoy()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Solo un ADMINISTRADOR puede comprar." << endl;
        cout << "Usuario: " << usuarioActual.getNombreUsuario() << endl;
        cout << "================================" << endl;
        Consola::pausa();
        return false;
    }

    auto storage = crearStorageAlmacen();

    struct SugerenciaCompra
    {
        Productos producto;
        string eanPrincipal;
        string eanComparador;
        bool tieneComparador;
        double precioMinimo;
        double precioMaximo;
        double diferenciaPorcentaje;
        string mejorProveedor;
        int cantidadSugerida;
        int cantidadDecidida;
        string revisionPrecio;
        string detalleRevision;
        string estadoCompra;
    };

    auto productos = storage.get_all<Productos>(order_by(&Productos::getNombreProducto));
    auto eanes = storage.get_all<EanProductos>();

    map<int, vector<string>> eanesPorProducto;
    map<int, string> eanPrincipalPorProducto;
    for (auto& ean : eanes)
    {
        eanesPorProducto[ean.getIdProductoorigen()].push_back(ean.getEanProductos());
        if (ean.getEanEsPrincipal())
        {
            eanPrincipalPorProducto[ean.getIdProductoorigen()] = ean.getEanProductos();
        }
    }

    auto comparador = storage.get_all<Comparador>();
    map<string, Comparador> comparadorPorEan;
    for (auto& comp : comparador)
    {
        auto encontrado = comparadorPorEan.find(comp.getCodigoEanSepa());
        if (encontrado == comparadorPorEan.end() ||
            comp.getMejorPrecio() < encontrado->second.getMejorPrecio())
        {
            comparadorPorEan[comp.getCodigoEanSepa()] = comp;
        }
    }

    auto listaSistema = storage.get_all<ListasDeSistema>();
    vector<string> revisiones;
    vector<string> estados;
    if (!listaSistema.empty())
    {
        revisiones = separarLista(listaSistema.front().getRevisionPrecio());
        estados = separarLista(listaSistema.front().getEstadoCompra());
    }
    if (revisiones.empty())
    {
        revisiones = {"REVISAR", "OK", "MAL"};
    }
    if (estados.empty())
    {
        estados = {"PENDIENTE", "COMPRADO", "OMITIDO"};
    }

    vector<SugerenciaCompra> sugerencias;

    for (auto& producto : productos)
    {
        if (producto.getStockActual() > producto.getStockMinimo())
        {
            continue;
        }

        SugerenciaCompra s;
        s.producto = producto;
        s.eanPrincipal = eanPrincipalPorProducto[producto.getIdProducto()];
        s.cantidadSugerida = std::max(0, producto.getStockObjetivo() - producto.getStockActual());
        s.cantidadDecidida = s.cantidadSugerida;
        s.tieneComparador = false;
        s.precioMinimo = 0.0;
        s.precioMaximo = 0.0;
        s.diferenciaPorcentaje = 0.0;
        s.mejorProveedor = "SIN COMPARADOR";
        s.revisionPrecio = "REVISAR";
        s.detalleRevision = "EAN no figura en comparador";
        s.estadoCompra = "PENDIENTE";

        for (auto& ean : eanesPorProducto[producto.getIdProducto()])
        {
            auto comp = comparadorPorEan.find(ean);
            if (comp == comparadorPorEan.end())
            {
                continue;
            }

            if (!s.tieneComparador || comp->second.getMejorPrecio() < s.precioMinimo)
            {
                s.tieneComparador = true;
                s.eanComparador = ean;
                s.precioMinimo = comp->second.getMejorPrecio();
                s.precioMaximo = s.precioMinimo + comp->second.getDiferenciaMaxMin();
                s.diferenciaPorcentaje = s.precioMaximo > 0.0
                    ? ((s.precioMaximo - s.precioMinimo) / s.precioMaximo) * 100.0
                    : 0.0;
                s.mejorProveedor = comp->second.getMayoristaMasBarato();
            }
        }

        if (s.tieneComparador)
        {
            s.revisionPrecio = "REVISAR";
            s.detalleRevision = "Proveedor asignado por comparador";
        }

        sugerencias.push_back(s);
    }

    if (sugerencias.empty())
    {
        cout << endl << "No hay productos con stock actual <= stock minimo." << endl;
        Consola::pausa();
        return false;
    }

    auto porcentaje = [](double valor)
    {
        ostringstream salida;
        salida << fixed << setprecision(2) << valor;
        return salida.str();
    };

    auto mostrarLista = [&]()
    {
        Selector::pantallaSeccion(
            "COMPRAR HOY - STOCK BAJO",
            "Productos con stock actual <= stock minimo");
        for (auto& s : sugerencias)
        {
            cout << "---------------------------------------------------------------" << endl;
            cout << " ID " << s.producto.getIdProducto()
                 << " | EAN principal: " << (s.eanPrincipal.empty() ? "SIN EAN" : s.eanPrincipal) << endl;
            cout << " Producto: " << s.producto.getNombreProducto() << endl;
            cout << " Marca   : " << s.producto.getMarcaProducto() << endl;
            cout << " Stock   : actual " << s.producto.getStockActual()
                 << " | minimo " << s.producto.getStockMinimo()
                 << " | objetivo " << s.producto.getStockObjetivo() << endl;
            cout << " Cantidad: sugerida " << s.cantidadSugerida
                 << " | decidida " << s.cantidadDecidida << endl;
            cout << " Comparador: min $" << dinero(s.precioMinimo)
                 << " | max $" << dinero(s.precioMaximo)
                 << " | dif " << porcentaje(s.diferenciaPorcentaje) << "%"
                 << " | proveedor: " << s.mejorProveedor << endl;
            if (!s.eanComparador.empty() && s.eanComparador != s.eanPrincipal)
            {
                cout << " EAN comparador: " << s.eanComparador << endl;
            }
            cout << " Revision : " << s.revisionPrecio
                 << " | " << s.detalleRevision << endl;
            cout << " Estado   : " << s.estadoCompra << endl;
        }
        cout << "===============================================================" << endl;
        Consola::pausa();
    };

    while (true)
    {
        int opcion = Selector::elegirOpcion("Comprar hoy",
        {
            {1, "Ver lista de faltantes"},
            {2, "Decidir un producto"},
            {3, "Confirmar compras"},
            {0, "Salir sin comprar"}
        });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            cout << "No se realizo ninguna compra." << endl;
            Consola::pausa();
            return false;
        }

        if (opcion == 1)
        {
            mostrarLista();
            continue;
        }

        if (opcion == 2)
        {
            vector<pair<int, string>> opciones;
            for (auto& s : sugerencias)
            {
                ostringstream texto;
                texto << s.producto.getNombreProducto()
                      << " | Stock: " << s.producto.getStockActual()
                      << "/" << s.producto.getStockMinimo()
                      << " | Sugerida: " << s.cantidadSugerida
                      << " | Decidida: " << s.cantidadDecidida
                      << " | " << s.estadoCompra;
                opciones.push_back(make_pair(s.producto.getIdProducto(), texto.str()));
            }

            int idProducto = Selector::elegirDeLista(
                "Comprar hoy - Elegir producto",
                opciones);
            if (idProducto == Selector::CANCELADO)
            {
                continue;
            }

            SugerenciaCompra* s = nullptr;
            for (auto& item : sugerencias)
            {
                if (item.producto.getIdProducto() == idProducto)
                {
                    s = &item;
                    break;
                }
            }
            if (s == nullptr)
            {
                continue;
            }

            cout << endl << "Producto: " << s->producto.getNombreProducto() << endl;
            cout << "Stock actual: " << s->producto.getStockActual()
                 << " | minimo: " << s->producto.getStockMinimo()
                 << " | objetivo: " << s->producto.getStockObjetivo() << endl;
            cout << "Cantidad sugerida: " << s->cantidadSugerida << endl;

            int cantidadDecidida = s->cantidadDecidida;
            if (!Entrada::leerEntero("Cantidad decidida (Enter = " + to_string(s->cantidadDecidida) + "): ", cantidadDecidida, 0, 1000000000, true))
            {
                cout << "Sin entrada. Se mantiene la cantidad anterior." << endl;
            }
            else
            {
                s->cantidadDecidida = cantidadDecidida;
            }

            vector<pair<int, string>> opcionesRevision;
            for (size_t i = 0; i < revisiones.size(); i++)
            {
                opcionesRevision.push_back(make_pair((int)i + 1, revisiones[i]));
            }
            int revisionElegida = Selector::elegirOpcion("Revision de precio", opcionesRevision);
            if (revisionElegida >= 1 && revisionElegida <= (int)revisiones.size())
            {
                s->revisionPrecio = revisiones[revisionElegida - 1];
            }

            string detalle = s->detalleRevision;
            if (!Entrada::leerTextoLibre("Detalle de revision (Enter = mantener): ", detalle, false, s->detalleRevision))
            {
                cout << "Sin entrada. Se mantiene el detalle anterior." << endl;
            }
            else
            {
                s->detalleRevision = detalle;
            }

            vector<pair<int, string>> opcionesEstado;
            for (size_t i = 0; i < estados.size(); i++)
            {
                opcionesEstado.push_back(make_pair((int)i + 1, estados[i]));
            }
            int estadoElegido = Selector::elegirOpcion("Estado de compra", opcionesEstado);
            if (estadoElegido >= 1 && estadoElegido <= (int)estados.size())
            {
                s->estadoCompra = estados[estadoElegido - 1];
            }

            cout << "Decision guardada para " << s->producto.getNombreProducto() << "." << endl;
            Consola::pausa();
            continue;
        }

        if (opcion == 3)
        {
            Selector::pantallaSeccion("CONFIRMAR COMPRA", "Revise los productos y confirme la compra");

            int comprados = 0;
            double totalEstimado = 0.0;
            for (auto& s : sugerencias)
            {
                if (s.estadoCompra == "COMPRADO" && s.cantidadDecidida > 0)
                {
                    comprados++;
                    if (s.tieneComparador)
                    {
                        totalEstimado += s.precioMinimo * s.cantidadDecidida;
                    }
                }
            }

            if (comprados == 0)
            {
                cout << "No hay productos marcados como COMPRADO con cantidad mayor a cero." << endl;
                Consola::pausa();
                continue;
            }

            cout << "Productos a comprar: " << comprados << endl;
            cout << "Costo estimado (solo con comparador): $" << dinero(totalEstimado) << endl;
            if (!Selector::confirmar("¿Confirmar la compra?"))
            {
                continue;
            }

            int movimientos = 0;
            try
            {
                storage.transaction([&]() mutable {

                    for (auto& s : sugerencias)
                    {
                        if (s.estadoCompra != "COMPRADO" || s.cantidadDecidida <= 0)
                        {
                            continue;
                        }

                        string ean = s.eanComparador;
                        if (ean.empty())
                        {
                            ean = s.eanPrincipal;
                        }
                        if (ean.empty())
                        {
                            ean = "SIN EAN";
                        }

                        string referencia = "COMPRA HOY - " + s.mejorProveedor;
                        if (s.tieneComparador)
                        {
                            referencia += " - $" + dinero(s.precioMinimo);
                        }
                        referencia += " - " + s.revisionPrecio;
                        if (!s.detalleRevision.empty())
                        {
                            referencia += " - " + s.detalleRevision;
                        }

                        MovimientoStock movimiento = armarMovimiento(
                            fechaHoraActual(),
                            s.producto,
                            ean,
                            "INGRESO",
                            "COMPRA HOY",
                            s.cantidadDecidida,
                            s.cantidadDecidida,
                            usuarioActual.getNombreUsuario() + " " + usuarioActual.getApellidoUsuario(),
                            referencia);
                        storage.insert(movimiento);
                        movimientos++;
                    }

                    return true;
                });
            }
            catch (const exception& e)
            {
                cout << "ERROR al confirmar la compra: " << e.what() << endl;
                Consola::pausa();
                return false;
            }

            for (auto& s : sugerencias)
            {
                if (s.estadoCompra != "COMPRADO" || s.cantidadDecidida <= 0)
                {
                    continue;
                }

                Productos actual = storage.get<Productos>(s.producto.getIdProducto());
                if (actual.getStockActual() >= 0 && actual.getRevisarStock())
                {
                    actual.setRevisarStock(false);
                    storage.update(actual);
                }
            }

            cout << endl << "Compras confirmadas: " << movimientos << " producto(s)." << endl;
            cout << "Movimientos INGRESO generados con motivo COMPRA HOY." << endl;
            Consola::pausa();
            return true;
        }
    }
}

void GestorBaseDatos::consultarComparador()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede consultar el Comparador." << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    Selector::pantallaSeccion(
        "CONSULTAR COMPARADOR",
        "Escriba el EAN a consultar | 0: cancelar");

    string ean;
    if (!Entrada::leerEan("EAN (0 para cancelar): ", ean, true))
    {
        cout << "Sin entrada." << endl;
        Consola::pausa();
        return;
    }

    Productos producto;
    bool tieneProducto = buscarProductoPorEan(ean, producto);

    vector<string> eanes;
    if (tieneProducto)
    {
        auto eanesProducto = storage.get_all<EanProductos>(
            where(c(&EanProductos::getIdProductoorigen) == producto.getIdProducto()));
        for (auto& e : eanesProducto)
        {
            eanes.push_back(e.getEanProductos());
        }
    }
    if (eanes.empty())
    {
        eanes.push_back(ean);
    }

    auto comparador = storage.get_all<Comparador>(
        order_by(&Comparador::getMejorPrecio));

    if (tieneProducto)
    {
        cout << " Producto: " << producto.getNombreProducto()
             << " (ID " << producto.getIdProducto() << ")" << endl;
    }
    else
    {
        cout << " El EAN no pertenece a un producto de la base." << endl;
    }

    bool encontrado = false;
    for (auto& e : eanes)
    {
        bool eanEncontrado = false;
        for (auto& comp : comparador)
        {
            if (comp.getCodigoEanSepa() != e)
            {
                continue;
            }

            if (!eanEncontrado)
            {
                cout << " ---------------------------------------------------------" << endl;
                cout << " EAN: " << e << endl;
                eanEncontrado = true;
            }

            cout << " Producto: " << comp.getProducto()
                 << " | Marca: " << comp.getMarca() << endl;
            cout << " Makro: $" << dinero(comp.getMakroBenavidez())
                 << " | Yaguar: $" << dinero(comp.getYaguarMaschwitz())
                 << " | Maxiconsumo: $" << dinero(comp.getMaxiconsumoPacheco())
                 << " | Vital: $" << dinero(comp.getVitalElTalar()) << endl;
            cout << " Mejor: $" << dinero(comp.getMejorPrecio())
                 << " | Proveedor: " << comp.getMayoristaMasBarato()
                 << " | Cant. precios: " << comp.getCantPrecios() << endl;
            cout << " Diferencia: $" << dinero(comp.getDiferenciaMaxMin())
                 << " | Ahorro: " << comp.getAhorroMaximo() << "%" << endl;
            encontrado = true;
        }
    }

    if (!encontrado)
    {
        cout << " No hay datos en el Comparador para ese EAN." << endl;
    }

    cout << "============================================================" << endl;
    Consola::pausa();
}

void GestorBaseDatos::compraHoyHistorial()
{
    auto storage = crearStorageAlmacen();

    auto movimientos = storage.get_all<MovimientoStock>(order_by(&MovimientoStock::getIdMovimiento));

    vector<MovimientoStock> compras;
    for (auto &mov : movimientos)
    {
        if (mov.getTipoMovimiento() == "INGRESO" &&
            (mov.getMotivo() == "COMPRA AUTOMATICA" || mov.getMotivo() == "COMPRA HOY"))
        {
            compras.push_back(mov);
        }
    }

    if (compras.empty())
    {
        cout << endl << "[!] No hay compras registradas." << endl;
        Consola::pausa();
        return;
    }

    const int ultimas = 30;
    int inicio = (int)compras.size() - ultimas;
    if (inicio < 0)
    {
        inicio = 0;
    }

    Consola::pantallaTitulo("HISTORIAL DE COMPRAS");
    for (int i = inicio; i < (int)compras.size(); i++)
    {
        MovimientoStock &mov = compras[i];
        cout << " ID de movimiento: " << mov.getIdMovimiento() << endl;
        cout << " Fecha     : " << mov.getFechaHora() << endl;
        cout << " Producto  : " << mov.getProducto() << endl;
        cout << " EAN       : " << mov.getEanLeido() << endl;
        cout << " Cantidad  : " << mov.getCantidad() << endl;
        cout << " Impacto   : +" << mov.getImpactoStock() << endl;
        cout << " Usuario   : " << mov.getUsuario() << endl;
        cout << " Referencia: " << mov.getReferencia() << endl;
        cout << " -----------------------------------------------------------" << endl;
    }
    cout << " Total de compras registradas: " << compras.size() << endl;
    cout << "============================================================" << endl;

    Consola::pausa();
}

bool GestorBaseDatos::compararEan(string eanAcomparar)
{
    string eanNormalizado;
    if (!Entrada::parseEan(eanAcomparar, eanNormalizado))
    {
        cout << "EAN invalido: debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
        return false;
    }

    eanAcomparar = eanNormalizado;

    auto storage = crearStorageAlmacen();

    auto eanes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanAcomparar));

    if (eanes.empty())
    {
        cout << "EAN desconocido: " << eanAcomparar << endl;
        return false;
    }

    EanProductos eanEncontrado = eanes.front();
    int idProducto = eanEncontrado.getIdProductoorigen();

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdProducto) == idProducto));

    if (productos.empty())
    {
        cout << "El EAN pertenece a un producto que no existe." << endl;
        Consola::pausa();
        return false;
    }

    Productos productoEncontrado = productos.front();

    cout << "EAN: " << eanAcomparar << endl;
    cout << "Pertenece al producto: " << productoEncontrado.getNombreProducto() << endl;
    cout << "ID de producto: " << productoEncontrado.getIdProducto() << endl;
    cout << "Tipo: " << (eanEncontrado.getEanEsAdicional() ? "ADICIONAL" : "PRINCIPAL") << endl;
    Consola::pausa();

    return true;
}

bool GestorBaseDatos::registrarEanPendiente(const string& ean, const string& origen)
{
    string eanNormalizado;
    if (!Entrada::parseEan(ean, eanNormalizado))
    {
        cout << "EAN invalido: debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto existentes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanNormalizado));
    if (!existentes.empty())
    {
        cout << "El EAN " << eanNormalizado << " ya pertenece a un producto." << endl;
        return false;
    }

    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    string usuarioNombre = usuario.getNombreUsuario() + " " + usuario.getApellidoUsuario();

    try
    {
        auto pendientes = storage.get_all<EanPendienteORM>(
            where(c(&EanPendienteORM::ean) == eanNormalizado));

        if (pendientes.empty())
        {
            EanPendienteORM pendiente;
            pendiente.ean = eanNormalizado;
            pendiente.fechaHora = fechaHoraActual();
            pendiente.usuario = usuarioNombre;
            pendiente.origen = origen.empty() ? "OPERACION" : origen;
            pendiente.estado = "PENDIENTE";
            pendiente.idProducto = 0;
            storage.insert(pendiente);
            cout << "EAN " << eanNormalizado << " derivado a Alta de producto." << endl;
            return true;
        }

        EanPendienteORM pendiente = pendientes.front();
        if (pendiente.estado == "PENDIENTE")
        {
            cout << "El EAN " << eanNormalizado << " ya esta pendiente de alta." << endl;
            return false;
        }

        pendiente.fechaHora = fechaHoraActual();
        pendiente.usuario = usuarioNombre;
        pendiente.origen = origen.empty() ? "OPERACION" : origen;
        pendiente.estado = "PENDIENTE";
        pendiente.idProducto = 0;
        pendiente.fechaHoraProceso.clear();
        pendiente.usuarioProceso.clear();
        pendiente.observacion.clear();
        storage.update(pendiente);
        cout << "EAN " << eanNormalizado << " reabierto en pendientes." << endl;
        return true;
    }
    catch (const exception& e)
    {
        cout << "ERROR al guardar el EAN pendiente: " << e.what() << endl;
        return false;
    }
}

int GestorBaseDatos::contarEanPendientes()
{
    try
    {
        auto storage = crearStorageAlmacen();
        return static_cast<int>(storage.count<EanPendienteORM>(
            where(c(&EanPendienteORM::estado) == string("PENDIENTE"))));
    }
    catch (const exception&)
    {
        return 0;
    }
}

vector<pair<int, string>> GestorBaseDatos::listarEanPendientes()
{
    vector<pair<int, string>> lista;

    try
    {
        auto storage = crearStorageAlmacen();
        auto pendientes = storage.get_all<EanPendienteORM>(
            where(c(&EanPendienteORM::estado) == string("PENDIENTE")),
            order_by(&EanPendienteORM::idPendiente));

        for (auto& pendiente : pendientes)
        {
            ostringstream texto;
            texto << pendiente.ean
                  << " | " << pendiente.fechaHora
                  << " | " << (pendiente.usuario.empty() ? "-" : pendiente.usuario)
                  << " | " << (pendiente.origen.empty() ? "-" : pendiente.origen);
            lista.push_back(make_pair(pendiente.idPendiente, texto.str()));
        }
    }
    catch (const exception& e)
    {
        cout << "ERROR al listar EAN pendientes: " << e.what() << endl;
    }

    return lista;
}

bool GestorBaseDatos::obtenerEanPendiente(int idPendiente, string& ean)
{
    if (idPendiente <= 0)
    {
        return false;
    }

    try
    {
        auto storage = crearStorageAlmacen();
        auto pendientes = storage.get_all<EanPendienteORM>(
            where(c(&EanPendienteORM::idPendiente) == idPendiente));
        if (pendientes.empty() || pendientes.front().estado != "PENDIENTE")
        {
            return false;
        }

        ean = pendientes.front().ean;
        return true;
    }
    catch (const exception&)
    {
        return false;
    }
}

bool GestorBaseDatos::marcarEanPendienteProcesado(const string& ean, int idProducto)
{
    string eanNormalizado;
    if (!Entrada::parseEan(ean, eanNormalizado))
    {
        return false;
    }

    try
    {
        auto storage = crearStorageAlmacen();
        auto pendientes = storage.get_all<EanPendienteORM>(
            where(c(&EanPendienteORM::ean) == eanNormalizado));
        if (pendientes.empty() || pendientes.front().estado != "PENDIENTE")
        {
            return false;
        }

        ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
        EanPendienteORM pendiente = pendientes.front();
        pendiente.estado = "PROCESADO";
        pendiente.idProducto = idProducto;
        pendiente.fechaHoraProceso = fechaHoraActual();
        pendiente.usuarioProceso = usuario.getNombreUsuario() + " " + usuario.getApellidoUsuario();
        storage.update(pendiente);
        return true;
    }
    catch (const exception&)
    {
        return false;
    }
}

bool GestorBaseDatos::marcarEanPendienteDescartado(int idPendiente, const string& observacion)
{
    if (idPendiente <= 0)
    {
        return false;
    }

    try
    {
        auto storage = crearStorageAlmacen();
        auto pendientes = storage.get_all<EanPendienteORM>(
            where(c(&EanPendienteORM::idPendiente) == idPendiente));
        if (pendientes.empty() || pendientes.front().estado != "PENDIENTE")
        {
            return false;
        }

        ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
        EanPendienteORM pendiente = pendientes.front();
        pendiente.estado = "DESCARTADO";
        pendiente.fechaHoraProceso = fechaHoraActual();
        pendiente.usuarioProceso = usuario.getNombreUsuario() + " " + usuario.getApellidoUsuario();
        pendiente.observacion = observacion;
        storage.update(pendiente);
        return true;
    }
    catch (const exception&)
    {
        return false;
    }
}

bool GestorBaseDatos::guardarDatosCaja(CajaDiaria &objCaja)
{
    ////funcion para guardar los datos en la base:
    auto almacenDatos = crearStorageAlmacen();
    CajaDiariaORM datosGuardar;
    datosGuardar.idCaja = 0;
    datosGuardar.responsable = objCaja.getResponsable();
    datosGuardar.fechaApertura = objCaja.getFechaApertura();
    datosGuardar.fechaCierre = objCaja.getFechaCierre();
    datosGuardar.estadoCaja = objCaja.getEstadoCaja();
    datosGuardar.motivo = objCaja.getMotivo();
    datosGuardar.recaudacionDia = objCaja.getRecaudacionDia();
    datosGuardar.saldoInicial = objCaja.getSaldoInicial();
    try
    {
        
        
        int idGenerado;
        idGenerado = almacenDatos.insert(datosGuardar);
        objCaja.setIdCaja(idGenerado);
        return true; 

    }
    catch(const exception& e)
    {
       cout << "Error al abrir la caja para guardar:" <<endl;
       system ("pause");
       return false;
    }

}

bool GestorBaseDatos::actualizarDatosCaja(CajaDiaria &objActualizar)
{
    auto almacenCaja = crearStorageAlmacen();

    try
    {
        
         CajaDiariaORM datos = almacenCaja.get<CajaDiariaORM>(objActualizar.getIdCaja());

        datos.responsable = objActualizar.getResponsable();
        datos.fechaApertura = objActualizar.getFechaApertura();
        datos.fechaCierre = objActualizar.getFechaCierre();
        datos.estadoCaja = objActualizar.getEstadoCaja();
        datos.saldoInicial = objActualizar.getSaldoInicial();
        datos.recaudacionDia = objActualizar.getRecaudacionDia();
        datos.motivo = objActualizar.getMotivo();

        almacenCaja.update(datos);
        return true;
        
    }
    catch(const exception& e)
    {
        cout << "error al actulizar datos!!" <<endl;
        system("pause");
        return false;    
    }
    
  
}
 

bool GestorBaseDatos::AgregarEanAProducto(int idProducto, const string& eanNuevo)
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede agregar EAN a un producto." << endl;
        Consola::pausa();
        return false;
    }

    string eanNormalizado;
    if (!Entrada::parseEan(eanNuevo, eanNormalizado))
    {
        cout << "El EAN debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
        Consola::pausa();
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdProducto) == idProducto));
    if (productos.empty())
    {
        cout << "No existe el producto con ID " << idProducto << "." << endl;
        Consola::pausa();
        return false;
    }
    Productos producto = productos.front();

    auto eanesExistentes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanNormalizado));
    if (!eanesExistentes.empty())
    {
        EanProductos eanExistente = eanesExistentes.front();
        cout << "El EAN " << eanNormalizado << " ya existe en la base de datos." << endl;

        auto productosDuenio = storage.get_all<Productos>(
            where(c(&Productos::getIdProducto) == eanExistente.getIdProductoorigen()));
        if (!productosDuenio.empty())
        {
            cout << "Pertenece al producto: " << productosDuenio.front().getNombreProducto()
                 << " (ID " << productosDuenio.front().getIdProducto() << ")." << endl;
        }

        if (eanExistente.getIdProductoorigen() == idProducto)
        {
            cout << "Ya esta asociado a este producto." << endl;
        }
        else
        {
            cout << "No se puede asignar a otro producto." << endl;
        }

        Consola::pausa();
        return false;
    }

    auto principales = storage.get_all<EanProductos>(
        where(c(&EanProductos::getIdProductoorigen) == idProducto
              and c(&EanProductos::getEanEsPrincipal) == true));
    bool seraPrincipal = principales.empty();

    EanProductos nuevo;
    nuevo.setEanProductos(eanNormalizado);
    nuevo.setIdProductoorigen(idProducto);
    nuevo.setEanEsPrincipal(seraPrincipal);
    nuevo.setEanEsAdicional(!seraPrincipal);

    try
    {
        storage.insert(nuevo);
    }
    catch (const exception& e)
    {
        cout << "ERROR al guardar el EAN: " << e.what() << endl;
        Consola::pausa();
        return false;
    }

    cout << endl << "EAN agregado correctamente." << endl;
    cout << " EAN           : " << eanNormalizado << endl;
    cout << " Producto      : " << producto.getNombreProducto() << endl;
    cout << " ID de producto: " << producto.getIdProducto() << endl;
    cout << " Tipo          : " << (seraPrincipal ? "PRINCIPAL" : "ADICIONAL") << endl;
    if (seraPrincipal)
    {
        cout << " (El producto no tenia EAN principal; este quedo como principal.)" << endl;
    }
    Consola::pausa();

    marcarEanPendienteProcesado(eanNormalizado, idProducto);
    return true;
}

bool GestorBaseDatos::AgregarEanAProductoConSeleccion(const string& eanNuevo)
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede agregar EAN a un producto." << endl;
        Consola::pausa();
        return false;
    }

    string eanNormalizado;
    if (!Entrada::parseEan(eanNuevo, eanNormalizado))
    {
        cout << "El EAN debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
        Consola::pausa();
        return false;
    }

    auto storage = crearStorageAlmacen();

    auto eanesExistentes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanNormalizado));
    if (!eanesExistentes.empty())
    {
        EanProductos eanExistente = eanesExistentes.front();
        cout << "El EAN " << eanNormalizado << " ya existe en la base de datos." << endl;

        auto productosDuenio = storage.get_all<Productos>(
            where(c(&Productos::getIdProducto) == eanExistente.getIdProductoorigen()));
        if (!productosDuenio.empty())
        {
            cout << "Pertenece al producto: " << productosDuenio.front().getNombreProducto()
                 << " (ID " << productosDuenio.front().getIdProducto() << ")." << endl;
        }

        Consola::pausa();
        return false;
    }

    int idCategoria = elegirCategoria("EAN adicional - Elegir categoria");
    if (idCategoria == Selector::CANCELADO)
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    int idSubcategoria = elegirSubcategoria(idCategoria);
    if (idSubcategoria == Selector::CANCELADO)
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdSubcategoria) == idSubcategoria),
        order_by(&Productos::getNombreProducto));

    if (productos.empty())
    {
        cout << "No hay productos cargados en esa subcategoria." << endl;
        Consola::pausa();
        return false;
    }

    vector<pair<int, string>> listaProductos;
    for (auto& prod : productos)
    {
        ostringstream texto;
        texto << prod.getNombreProducto()
              << " | Precio: $" << dinero(prod.getPrecio())
              << " | Stock: " << prod.getStockActual();
        if (productoRequiereRevisionStock(prod))
        {
            texto << " | REVISAR STOCK";
        }
        listaProductos.push_back(make_pair(prod.getIdProducto(), texto.str()));
    }

    int idProducto = Selector::elegirDeLista(
        "EAN adicional - Elegir producto",
        listaProductos);
    if (idProducto == Selector::CANCELADO)
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    string nombreProducto = "";
    for (auto& prod : productos)
    {
        if (prod.getIdProducto() == idProducto)
        {
            nombreProducto = prod.getNombreProducto();
            break;
        }
    }

    if (!Selector::confirmar("¿Agregar el EAN " + eanNormalizado + " al producto " + nombreProducto + "?"))
    {
        cout << "Operacion cancelada." << endl;
        Consola::pausa();
        return false;
    }

    return AgregarEanAProducto(idProducto, eanNormalizado);
}

void GestorBaseDatos::AgregarEanAProductoDesdeMenu()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Solo un ADMINISTRADOR puede agregar EAN a un producto." << endl;
        Consola::pausa();
        return;
    }

    Selector::pantallaSeccion("AGREGAR EAN A PRODUCTO EXISTENTE", "Escriba el EAN nuevo | 0: cancelar");

    string eanNuevo;
    if (!Entrada::leerEan("EAN nuevo (0 para cancelar): ", eanNuevo, true))
    {
        cout << "Sin entrada. Operacion cancelada." << endl;
        Consola::pausa();
        return;
    }

    AgregarEanAProductoConSeleccion(eanNuevo);
}

void GestorBaseDatos::ingresoStockManual()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR" &&
        usuarioActual.getRolUsuario() != "LOGISTICA")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Usted no tiene permisos para ingresar stock." << endl;
        cout << "Usuario: " << usuarioActual.getNombreUsuario() << endl;
        cout << "Su rol de " << usuarioActual.getRolUsuario() << " no esta autorizado." << endl;
        cout << "================================" << endl;
        Consola::pausa();
        return;
    }

    auto storage = crearStorageAlmacen();

    Selector::pantallaSeccion("INGRESO DE STOCK", "Escriba el EAN y la cantidad recibida | 0: cancelar");

    string eanLeido;
    if (!Entrada::leerEan("EAN del producto (0 para cancelar): ", eanLeido, true))
    {
        cout << "Sin entrada. Ingreso cancelado." << endl;
        Consola::pausa();
        return;
    }

    auto eanes = storage.get_all<EanProductos>(
        where(c(&EanProductos::getEanProductos) == eanLeido));
    if (eanes.empty())
    {
        cout << "El EAN " << eanLeido << " no esta registrado." << endl;
        registrarEanPendiente(eanLeido, "INGRESO DE STOCK");
        Consola::pausa();
        return;
    }

    EanProductos eanEncontrado = eanes.front();
    int idProducto = eanEncontrado.getIdProductoorigen();

    auto productos = storage.get_all<Productos>(
        where(c(&Productos::getIdProducto) == idProducto));
    if (productos.empty())
    {
        cout << "El EAN pertenece a un producto que no existe." << endl;
        Consola::pausa();
        return;
    }

    Productos producto = productos.front();

    cout << endl;
    cout << "Producto      : " << producto.getNombreProducto() << endl;
    cout << "ID de producto: " << producto.getIdProducto() << endl;
    cout << "EAN leido     : " << eanLeido << endl;
    cout << "Tipo de EAN   : " << (eanEncontrado.getEanEsAdicional() ? "ADICIONAL" : "PRINCIPAL") << endl;
    cout << "Stock actual  : " << producto.getStockActual() << endl;

    int cantidad = 0;
    if (!Entrada::leerEntero("Cantidad a ingresar (0 para cancelar): ", cantidad, 0, 1000000000))
    {
        cout << endl << "Sin entrada. Ingreso cancelado." << endl;
        Consola::pausa();
        return;
    }

    if (cantidad == 0)
    {
        cout << "Ingreso cancelado." << endl;
        Consola::pausa();
        return;
    }

    int stockAnterior = producto.getStockActual();
    int stockNuevo = stockAnterior + cantidad;

    MovimientoStock movimiento = armarMovimiento(
        fechaHoraActual(),
        producto,
        eanLeido,
        "INGRESO",
        "INGRESO MANUAL",
        cantidad,
        cantidad,
        usuarioActual.getNombreUsuario() + " " + usuarioActual.getApellidoUsuario(),
        "INGRESO MANUAL");

    try
    {
        storage.transaction([&]() mutable {
            producto.setStockActual(stockNuevo);
            producto.setRevisarStock(stockNuevo < 0);
            storage.update(producto);
            storage.insert(movimiento);
            return true;
        });
    }
    catch (const exception& e)
    {
        cout << "ERROR al registrar el ingreso: " << e.what() << endl;
        Consola::pausa();
        return;
    }

    cout << endl << "Ingreso registrado correctamente." << endl;
    cout << " Cantidad      : +" << cantidad << endl;
    cout << " Stock anterior: " << stockAnterior << endl;
    cout << " Stock nuevo   : " << stockNuevo << endl;
    cout << " Movimiento    : INGRESO / INGRESO MANUAL" << endl;
    Consola::pausa();
}

vector <Ventas> GestorBaseDatos::datosVentas()
{
    /////Funcion con datos para usar para mostrar los datos en la caja
    auto abrirAlmacen = crearStorageAlmacen();
    auto ventasORM = abrirAlmacen.get_all<VentaORM>(order_by(&VentaORM::idVenta));
    vector <Ventas> listaDatos;

    for (auto &cilado : ventasORM)
    {
        Ventas datos;

        datos.setIdVenta(cilado.idVenta);
        datos.setFechaVenta(cilado.fechaHora);
        datos.setVendedor(cilado.vendedor);
        datos.setTotalVenta(cilado.totalVenta);
        datos.setTotalPagado(cilado.totalPagado);
        datos.setDiferenciaPago(cilado.diferenciaPago);
        datos.setEstadoVenta(cilado.estadoVenta == "CONFIRMADA");
        datos.setTipoMovimiento(cilado.tipoMovimiento);
        datos.setAnuladaPor(cilado.anuladaPor);
        datos.setFechaHoraAnulacion(cilado.fechaHoraAnulacion);
        datos.setMotivoAnulacion(cilado.motivoAnulacion);
        datos.setObservacion(cilado.observacion);

        listaDatos.push_back(datos);
    }

    return listaDatos;
}

void GestorBaseDatos::mostrarCaja()
{
    Consola::limpiarPantalla();
    auto traerCaja = crearStorageAlmacen();
    auto mostrarCaja = traerCaja.get_all<CajaDiariaORM>(order_by(&CajaDiariaORM::idCaja));
    for (auto &cicladoDatos : mostrarCaja)
    {
        cout << "Guardado:" << cicladoDatos.recaudacionDia <<endl;
        if (cicladoDatos.recaudacionDia == 0)
        {
            cout << "no hay nada guardado:" <<endl;
        }

    }
    system("pause");
}