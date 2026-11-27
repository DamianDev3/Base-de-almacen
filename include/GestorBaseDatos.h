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
void mostrarVentaPorId(int idVenta, const std::string& titulo = "DETALLE DE VENTA", bool permitirAnulacion = false);
void historialVentas();
bool anularVentaDesdeHistorial(int idVenta);
bool anularVentaConfirmada(int idVenta, const std::string& motivo, const std::string& observacion);
void mostrarUltimoDetalle();
void mostrarUltimoPago();
int elegirCategoria(const std::string& titulo);
int elegirSubcategoria(int idCategoria);
std::string elegirUnidad();
bool AltaDeProducto(Productos& producto, const std::string& eanPrincipal);
void AltaDeUsuario(std::string,std::string,std::string,std::string);
void CompraAutomatica(Productos);
void MovimientosStock();
bool consultarStock();
bool generarCompraDehoy();
void compraHoyHistorial();
void consultarComparador();
bool compararEan(std::string);
bool AgregarEanAProducto(int idProducto, const std::string& eanNuevo);
bool AgregarEanAProductoConSeleccion(const std::string& eanNuevo);
void AgregarEanAProductoDesdeMenu();

bool registrarEanPendiente(const std::string& ean, const std::string& origen);
int contarEanPendientes();
std::vector<std::pair<int, std::string>> listarEanPendientes();
bool obtenerEanPendiente(int idPendiente, std::string& ean);
bool marcarEanPendienteProcesado(const std::string& ean, int idProducto);
bool marcarEanPendienteDescartado(int idPendiente, const std::string& observacion);

private:
bool buscarProductoPorEan(const std::string& ean, Productos& producto);
bool elegirProductoOperacion(const std::string& titulo, Productos& producto, std::string& eanLeido, bool registrarPendiente = true, int modoForzado = 0);
sqlite3* _db;
};

