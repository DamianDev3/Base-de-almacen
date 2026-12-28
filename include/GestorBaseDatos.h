#pragma once
#include "../lib/sqlite/sqlite3.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Productos.h"
#include "../include/Ventas.h"
#include "../include/CajaDiaria.h"
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace std;

class GestorBaseDatos
{
public:
    GestorBaseDatos();
    ~GestorBaseDatos();

    // guarda
    // Funciones que insertan, actualizan o eliminan datos en SQLite.
    void correccionStockGeneral();
    void ingresoStockManual();
    void SubcategoriasMod();
    void CategoriasMod();
    void venderProducto();
    void venderProductoCarrito();
    void venderProductoUnificado();
    void eliminarProducto();
    void registrarVenta();
    bool anularVentaDesdeHistorial(int idVenta);
    bool anularVentaConfirmada(int idVenta, const string& motivo, const string& observacion);
    bool AltaDeProducto(Productos& producto, const string& eanPrincipal);
    void AltaDeUsuario(string,string,string,string);
    void CompraAutomatica(Productos);
    bool generarCompraDehoy();
    bool AgregarEanAProducto(int idProducto, const string& eanNuevo);
    bool AgregarEanAProductoConSeleccion(const string& eanNuevo);
    void AgregarEanAProductoDesdeMenu();
    bool registrarEanPendiente(const string& ean, const string& origen);
    bool marcarEanPendienteProcesado(const string& ean, int idProducto);
    bool marcarEanPendienteDescartado(int idPendiente, const string& observacion);
    bool guardarDatosCaja(CajaDiaria&);
    bool actualizarDatosCaja (CajaDiaria&);
    // guarda (puede anular una venta si permitirAnulacion = true)
    void mostrarVentaPorId(int idVenta, const string& titulo = "DETALLE DE VENTA", bool permitirAnulacion = false);
    // guarda (desde el detalle permite anular una venta)
    void historialVentas();

    // no guarda
    // Funciones de conexion, consulta, seleccion o visualizacion.
    bool conectar(const char* nombreArchivo);
    void desconectar();
    bool buscarPorProducto(const char* eanBuscado);
    void mostrarBD(int limite = 30);
    void AlmacenInventario();
    void MostrarAlmacenDashboard();
    void buscarCategoria(int);
    ClaseUsuarios validarUsuario();
    void mostrarUltimaVenta();
    void mostrarUltimoDetalle();
    void mostrarUltimoPago();
    int elegirCategoria(const string& titulo);
    int elegirSubcategoria(int idCategoria);
    string elegirUnidad();
    void MovimientosStock();
    bool consultarStock();
    void compraHoyHistorial();
    void consultarComparador();
    bool compararEan(string);
    int contarEanPendientes();
    vector<pair<int, string>> listarEanPendientes();
    bool obtenerEanPendiente(int idPendiente, string& ean);
    vector<Ventas> datosVentas();
    void mostrarCaja();

private:
    // no guarda
    bool buscarProductoPorEan(const string& ean, Productos& producto);
    // guarda (puede registrar un EAN pendiente si registrarPendiente = true)
    bool elegirProductoOperacion(const string& titulo, Productos& producto, string& eanLeido, bool registrarPendiente = true, int modoForzado = 0);
    // muestra el inventario con buscador y filtros (estilo Base de almacen) para elegir un producto
    bool elegirProductoDeInventario(const string& titulo, const vector<string>& resumenCarrito, Productos& productoElegido, string& eanLeido);
    sqlite3* _db;
};

