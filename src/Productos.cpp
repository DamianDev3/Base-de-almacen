#include "../include/Productos.h"
#include "../include/GestorBaseDatos.h"
#include "../include/Selector.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Entrada.h"
#include "../include/Consola.h"
#include <cstring>
#include <string>
#include <iostream>
using namespace std;
Productos::Productos()
{
    _idProducto = 0;
    _Nombreproducto = "sin_nombre"; 
    _marcaProducto = "sin_marca";
    _variantes = "sin_variantes";
    _caracteristicas = "sin_caracteristicas";
    _envase = "sin_envase";
    _contenidoXunidad = "sin_contenido";
    _unidad = "sin_unidad";
    _unidades = 0;
    _precioVenta = 0.0;
    _stockActual = 0;
    _stockMinimo = 0;
    _stockObjetivo = 0;
    _idCategoria = 0;
    _idSubcategoria = 0;
    _observacion = "sin_observacion";
    _bloqueadoVenta = false;
    _revisarStock = false;
}

Productos::Productos(int idProducto, string Nombreproducto, string marcaProducto, string variantes, string caracteristicas, string envase, string contenido, string unidad, int unidades, double precioVenta, int stockActual, int stockMinimo, int stockObjetivo, int idCategoria, int idSubcategoria, string observacion)
{
    _idProducto = idProducto;
    _Nombreproducto = Nombreproducto;
    _marcaProducto = marcaProducto;
    _variantes = variantes;
    _caracteristicas = caracteristicas;
    _envase = envase;
    _contenidoXunidad = contenido;
    _unidad = unidad;
    _unidades = unidades;
    _precioVenta = precioVenta;
    _stockActual = stockActual;
    _stockMinimo = stockMinimo;
    _stockObjetivo = stockObjetivo;
    _idCategoria = idCategoria;
    _idSubcategoria = idSubcategoria;
    _observacion = observacion;
    _bloqueadoVenta = false;
    _revisarStock = false;
}

void Productos::setIdProducto(int idProducto)
{
    _idProducto = idProducto;
}

void Productos::setNombreProducto(string nombreProducto) {
    _Nombreproducto = nombreProducto;
}

void Productos::setMarcaProducto(string marcaProducto) {
    _marcaProducto = marcaProducto;
}

void Productos::setVariantes(string variantes) {
    _variantes = variantes;
}

void Productos::setCaracteristicas(string caracteristicas)
{
    _caracteristicas = caracteristicas;
}

void Productos::setEnvase(string envase)
{
    _envase = envase;
}

void Productos::setContenido(string contenido) {
    _contenidoXunidad = contenido;
}

void Productos::setUnidad(string unidad)
{
    _unidad = unidad;
}

void Productos::setUnidades(int unidades) {
    _unidades = unidades;
}

void Productos::setPrecio(double precio) {
    _precioVenta = precio;
}

void Productos::setStockMinimo(int stockMinimo) {
    _stockMinimo = stockMinimo;
}

void Productos::setStockObjetivo(int stockObjetivo) {
    _stockObjetivo = stockObjetivo;
}

void Productos::setStockActual(int stockActual) {
    _stockActual = stockActual;
}

void Productos::setIdCategoria(int idCategoria) {
    _idCategoria = idCategoria;
}

void Productos::setIdSubcategoria(int idSubcategoria) {
    _idSubcategoria = idSubcategoria;
}

void Productos::setObservacion(string observacion)
{
    _observacion = observacion;
}

void Productos::setBloqueadoVenta(bool bloqueadoVenta)
{
    _bloqueadoVenta = bloqueadoVenta;
}

void Productos::setRevisarStock(bool revisarStock)
{
    _revisarStock = revisarStock;
}

int Productos::getIdProducto() const
{
    return _idProducto;
}

string Productos::getNombreProducto() const {
    return _Nombreproducto;
}

string Productos::getMarcaProducto() const {
    return _marcaProducto;
}

string Productos::getVariantes() const {
    return _variantes;
}

string Productos::getCaracteristicas() const
{
    return _caracteristicas;
}

string Productos::getEnvase() const
{
    return _envase;
}

string Productos::getContenido() const {
    return _contenidoXunidad;
}

string Productos::getUnidad() const
{
    return _unidad;
}

int Productos::getUnidades() const {
    return _unidades;
}

double Productos::getPrecio() const {
    return _precioVenta;
}

int Productos::getStockMinimo() const {
    return _stockMinimo;
}

int Productos::getStockObjetivo() const {
    return _stockObjetivo;
}

int Productos::getStockActual() const {
    return _stockActual;
}

int Productos::getIdCategoria() const {
    return _idCategoria;
}

int Productos::getIdSubcategoria() const {
    return _idSubcategoria;
}

string Productos::getObservacion() const
{
    return _observacion;
}

bool Productos::getBloqueadoVenta() const
{
    return _bloqueadoVenta;
}

bool Productos::getRevisarStock() const
{
    return _revisarStock;
}

void Productos::lecturaProducto()
{
    GestorBaseDatos datos;
    if(!datos.conectar("db/Almacen.db")) 
    {
        cout << "No se pudo conectar a la base de datos:" <<endl;
        return;
    }

    int idBuscado = datos.elegirCategoria("Leer producto - Elegir categoria");
    if (idBuscado != Selector::CANCELADO)
    {
        datos.buscarCategoria(idBuscado);
    }
    datos.desconectar(); 
}

void Productos::altaProducto()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Sin permisos para dar de alta un producto." << endl;
        Consola::pausa();
        return;
    }

    Consola::limpiarPantalla();

    GestorBaseDatos bd;

    const int pendientes = bd.contarEanPendientes();
    string etiquetaPendientes = "Ver EAN pendientes";
    if (pendientes > 0)
    {
        etiquetaPendientes += " (" + to_string(pendientes) + ")";
    }

    int opcion = Selector::elegirOpcion("Alta de producto",
    {
        {1, "Ingresar/escanear un EAN nuevo"},
        {2, etiquetaPendientes},
        {0, "Volver"}
    });

    if (opcion == 1)
    {
        formularioAlta("", true);
    }
    else if (opcion == 2)
    {
        procesarEanPendientes();
    }
}

void Productos::formularioAlta(const string& eanInicial, bool preguntarEsAdicional)
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Sin permisos para dar de alta un producto." << endl;
        Consola::pausa();
        return;
    }

    Selector::pantallaSeccion("ALTA DE PRODUCTO", "Complete la ficha del producto | 0: cancelar");

    GestorBaseDatos bd;

    auto cancelar = [&]()
    {
        cout << "Alta de producto cancelada." << endl;
        Consola::pausa();
    };

    string eanPrincipal = eanInicial;
    if (eanPrincipal.empty())
    {
        if (!Entrada::leerEan("EAN principal (0 para cancelar): ", eanPrincipal, true))
        {
            cancelar();
            return;
        }
    }
    else
    {
        cout << "EAN pendiente: " << eanPrincipal << endl;
    }

    if (bd.compararEan(eanPrincipal))
    {
        // compararEan ya mostro el producto al que pertenece el EAN.
        return;
    }

    if (preguntarEsAdicional && Selector::confirmar("¿Es un EAN adicional de un producto existente?"))
    {
        bd.AgregarEanAProductoConSeleccion(eanPrincipal);
        return;
    }

    _idCategoria = bd.elegirCategoria("Alta de producto - Elegir categoria");
    if (_idCategoria == Selector::CANCELADO)
    {
        cout << "Alta de producto cancelada." << endl;
        Consola::pausa();
        return;
    }

    _idSubcategoria = bd.elegirSubcategoria(_idCategoria);
    if (_idSubcategoria == Selector::CANCELADO)
    {
        cout << "Alta de producto cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (!Entrada::leerTextoLibre("Producto: ", _Nombreproducto, true, "")) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Marca (Enter = NO APLICA): ", _marcaProducto, false, "NO APLICA")) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Variante (Enter = NO APLICA): ", _variantes, false, "NO APLICA")) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Caracteristicas (Enter = NO APLICA): ", _caracteristicas, false, "NO APLICA")) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Envase (Enter = NO APLICA): ", _envase, false, "NO APLICA")) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Contenido por unidad (Enter = NO APLICA): ", _contenidoXunidad, false, "NO APLICA")) { cancelar(); return; }

    _unidad = bd.elegirUnidad();
    if (_unidad.empty())
    {
        cancelar();
        return;
    }

    if (!Entrada::leerEntero("Unidades por pack (1): ", _unidades, 1, 1000000000)) { cancelar(); return; }
    if (!Entrada::leerDecimal("Precio de venta: ", _precioVenta, 0.0, 1000000000.0)) { cancelar(); return; }
    if (!Entrada::leerEntero("Stock minimo: ", _stockMinimo, 0, 1000000000)) { cancelar(); return; }
    if (!Entrada::leerEntero("Stock objetivo: ", _stockObjetivo, _stockMinimo, 1000000000)) { cancelar(); return; }
    if (!Entrada::leerEntero("Cantidad inicial: ", _stockActual, 0, 1000000000)) { cancelar(); return; }
    if (!Entrada::leerTextoLibre("Observacion (Enter = SIN OBSERVACION): ", _observacion, false, "SIN OBSERVACION")) { cancelar(); return; }

    if (!bd.AltaDeProducto(*this, eanPrincipal))
    {
        cout << "No se pudo dar de alta el producto." << endl;
        Consola::pausa();
        return;
    }

    Selector::pantallaSeccion("ALTA DE PRODUCTO COMPLETADA", "Revise los datos del producto");
    cout << " ID de producto : " << _idProducto << endl;
    cout << " EAN            : " << eanPrincipal << endl;
    cout << " Producto       : " << _Nombreproducto << endl;
    cout << " ID de categoria: " << _idCategoria << endl;
    cout << " ID de subcategoria: " << _idSubcategoria << endl;
    cout << " Stock inicial  : " << _stockActual << endl;
    Consola::escribirLinea('=');
    Consola::pausa();
}

void Productos::procesarEanPendientes()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "Sin permisos para procesar EAN pendientes." << endl;
        Consola::pausa();
        return;
    }

    GestorBaseDatos bd;

    while (true)
    {
        auto pendientes = bd.listarEanPendientes();
        if (pendientes.empty())
        {
            cout << endl << "No hay EAN pendientes de alta." << endl;
            Consola::pausa();
            return;
        }

        int idPendiente = Selector::elegirDeLista(
            "EAN pendientes - Elegir uno",
            pendientes);
        if (idPendiente == Selector::CANCELADO)
        {
            return;
        }

        string ean;
        if (!bd.obtenerEanPendiente(idPendiente, ean))
        {
            cout << "No se pudo leer el EAN pendiente." << endl;
            Consola::pausa();
            continue;
        }

        int accion = Selector::elegirOpcion("EAN pendiente: " + ean,
        {
            {1, "Crear producto nuevo"},
            {2, "Vincular a un producto existente"},
            {3, "Descartar"},
            {0, "Volver"}
        });

        if (accion == Selector::CANCELADO || accion == 0)
        {
            return;
        }

        if (accion == 1)
        {
            formularioAlta(ean, false);
        }
        else if (accion == 2)
        {
            bd.AgregarEanAProductoConSeleccion(ean);
        }
        else if (accion == 3)
        {
            string observacion;
            Entrada::leerTextoLibre("Motivo/observacion (Enter = sin observacion): ", observacion, false, "");

            if (bd.marcarEanPendienteDescartado(idPendiente, observacion))
            {
                cout << "EAN " << ean << " descartado." << endl;
            }
            else
            {
                cout << "No se pudo descartar el EAN." << endl;
            }
            Consola::pausa();
        }
    }
}
