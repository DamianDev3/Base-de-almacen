#include "../include/Menus.h"
#include "Ventas.h"
#include "../include/Categorias.h"
#include "../include/subCategoria.h"
#include "../include/BasedeAlmacen.h"
#include "../include/GestorBaseDatos.h"
#include "../include/Productos.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Selector.h"
#include "../include/Consola.h"
#include "../include/MovimientoStock.h"
#include "windows.h"
#include <iostream>
using namespace std;

void Menus::MenuModificaciones()
{
    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    if (usuario.getRolUsuario() != "ADMINISTRADOR")
    {
        return;
    }

    GestorBaseDatos bd;

    while (true)
    {
        int opcion = Selector::elegirOpcion(
            "Modificaciones",
            {
                {1, "Modificar categorias"},
                {2, "Modificar subcategorias"},
                {0, "Volver"}
            });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            return;
        }

        if (opcion == 1)
        {
            bd.CategoriasMod();
        }
        else if (opcion == 2)
        {
            bd.SubcategoriasMod();
        }
    }
}

void Menus::MenuHistorial()
{
    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    if (usuario.getRolUsuario() != "ADMINISTRADOR" &&
        usuario.getRolUsuario() != "VENDEDOR")
    {
        return;
    }

    GestorBaseDatos bd;

    while (true)
    {
        int opcion = Selector::elegirOpcion(
            "Historial",
            {
                {1, "Ver historial de ventas"},
                {2, "Ver ultima venta"},
                {3, "Ver ultimo detalle"},
                {4, "Ver ultimo pago"},
                {0, "Volver"}
            });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            return;
        }

        if (opcion == 1)
        {
            bd.historialVentas();
        }
        else if (opcion == 2)
        {
            bd.mostrarUltimaVenta();
        }
        else if (opcion == 3)
        {
            bd.mostrarUltimoDetalle();
        }
        else if (opcion == 4)
        {
            bd.mostrarUltimoPago();
        }
    }
}

void Menus::Menugeneral()
{   
    
    bool condicion = false;
    Ventas venta;
    BasedeAlmacen almacen;
    Categorias cat;
    Productos productin;
    subCategoria subCat;
    GestorBaseDatos bd;
    ClaseUsuarios altaUser;
    MovimientoStock movimiento;

    ClaseUsuarios usuarioLogeado = bd.validarUsuario();

    if (usuarioLogeado.getRolUsuario() == "Usuario_sin_rol" ||
        usuarioLogeado.getNombreUsuario() == "Usuario_sin_nombre")
    {
        cout << "Inicio de sesion cancelado. Saliendo del programa." << endl;
        return;
    }

    ClaseUsuarios::setUsuarioLogeado(usuarioLogeado);

    do
    {
        const std::string rol = usuarioLogeado.getRolUsuario();
        const bool esAdmin = (rol == "ADMINISTRADOR");
        const bool esVendedor = (rol == "VENDEDOR");
        const bool esLogistica = (rol == "LOGISTICA");

        std::vector<std::pair<int, std::string>> opcionesDelMenu;

        if (esAdmin)
        {
            opcionesDelMenu.push_back({1, "Alta de usuario"});
        }

        opcionesDelMenu.push_back({2, "Mostrar Almacen"});
        opcionesDelMenu.push_back({3, "Leer producto"});

        if (esAdmin || esVendedor)
        {
            opcionesDelMenu.push_back({4, "Vender producto"});
            opcionesDelMenu.push_back({5, "Vender con carrito"});
        }

        if (esAdmin)
        {
            opcionesDelMenu.push_back({6, "Modificaciones"});
        }

        if (esAdmin || esVendedor)
        {
            opcionesDelMenu.push_back({7, "Historial"});
        }

        if (esAdmin || esLogistica)
        {
            opcionesDelMenu.push_back({8, "Modificar stock"});
            opcionesDelMenu.push_back({9, "Movimientos de stock"});
            opcionesDelMenu.push_back({10, "Ingreso de stock por EAN"});
        }

        if (esAdmin)
        {
            const int eanPendientes = bd.contarEanPendientes();
            std::string etiquetaAlta = "Alta de producto";
            if (eanPendientes > 0)
            {
                etiquetaAlta += " (" + std::to_string(eanPendientes) + " EAN pendiente(s))";
            }
            opcionesDelMenu.push_back({11, etiquetaAlta});

            opcionesDelMenu.push_back({12, "Agregar EAN a producto existente"});
            opcionesDelMenu.push_back({13, "Historial de compras"});
            opcionesDelMenu.push_back({14, "Consultar Comparador"});
            opcionesDelMenu.push_back({15, "Eliminar producto"});

            if (bd.consultarStock())
            {
                opcionesDelMenu.push_back({16, "Comprar hoy (stock bajo)"});
            }
        }

        opcionesDelMenu.push_back({0, "Salir del programa"});
        int opciones = Selector::elegirOpcion("Menu General", opcionesDelMenu);

        if (opciones == Selector::CANCELADO)
        {
  
            condicion = true;
            break;
        }

        switch (opciones)
        {
        case 1:
            altaUser.cargaDeUsuario();
            break;
        case 2:
            bd.AlmacenInventario();
            break;
        case 3:
            productin.lecturaProducto();
            break;
        case 4:
            bd.venderProducto();
            break;
        case 5:
            bd.venderProductoCarrito();
            break;
        case 6:
            MenuModificaciones();
            break;
        case 7:
            MenuHistorial();
            break;
        case 8:
            bd.correccionStockGeneral();
            break;
        case 9:
            bd.MovimientosStock();
            break;
        case 10:
            bd.ingresoStockManual();
            break;
       
       
        case 11:
            productin.altaProducto();
            break;

        case 12:
            bd.AgregarEanAProductoDesdeMenu();
            break;

        case 13:
            bd.compraHoyHistorial();
            break;

        case 14:
            bd.consultarComparador();
            break;

        case 15:
            bd.eliminarProducto();
            break;

        case 16:
            bd.generarCompraDehoy();
            break;

        case 0:

            Consola::limpiarPantalla();
            cout << "SALIENDO DEL PROGRAMA:" << endl;
            Consola::pausa();
            condicion = true;
            break;
        default:
            break;
        }
    } while (!condicion);
}
