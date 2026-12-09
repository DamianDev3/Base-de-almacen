#pragma once
#include "../lib/sqlite/sqlite3.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Productos.h"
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
bool conectar(const char* nombreArchivo);
void desconectar();
bool buscarPorProducto(const char* eanBuscado);
void mostrarBD(int limite = 30);
void AlmacenInventario();
void MostrarAlmacenDashboard();
void buscarCategoria(int);
ClaseUsuarios validarUsuario();
void correccionStockGeneral();
void ingresoStockManual();
void SubcategoriasMod();
void CategoriasMod();
void venderProducto();
void venderProductoCarrito();
void eliminarProducto();
void registrarVenta();
void mostrarUltimaVenta();
void mostrarVentaPorId(int idVenta, const string& titulo = "DETALLE DE VENTA", bool permitirAnulacion = false);
void historialVentas();
bool anularVentaDesdeHistorial(int idVenta);
bool anularVentaConfirmada(int idVenta, const string& motivo, const string& observacion);
void mostrarUltimoDetalle();
void mostrarUltimoPago();
int elegirCategoria(const string& titulo);
int elegirSubcategoria(int idCategoria);
string elegirUnidad();
bool AltaDeProducto(Productos& producto, const string& eanPrincipal);
void AltaDeUsuario(string,string,string,string);
void CompraAutomatica(Productos);
void MovimientosStock();
bool consultarStock();
bool generarCompraDehoy();
void compraHoyHistorial();
void consultarComparador();
bool compararEan(string);
bool AgregarEanAProducto(int idProducto, const string& eanNuevo);
bool AgregarEanAProductoConSeleccion(const string& eanNuevo);
void AgregarEanAProductoDesdeMenu();

bool registrarEanPendiente(const string& ean, const string& origen);
int contarEanPendientes();
vector<pair<int, string>> listarEanPendientes();
bool obtenerEanPendiente(int idPendiente, string& ean);
bool marcarEanPendienteProcesado(const string& ean, int idProducto);
bool marcarEanPendienteDescartado(int idPendiente, const string& observacion);

private:
bool buscarProductoPorEan(const string& ean, Productos& producto);
bool elegirProductoOperacion(const string& titulo, Productos& producto, string& eanLeido, bool registrarPendiente = true, int modoForzado = 0);
sqlite3* _db;
};

