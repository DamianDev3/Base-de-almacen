#include "../include/Menus.h"
#include "../include/GestorBaseDatos.h"
#include "../include/Productos.h"
#include "../include/ClaseUsuarios.h"
#include "../include/Selector.h"
#include "../include/Consola.h"
#include "../include/Entrada.h"
#include "../include/CajaDiaria.h"
#include "../include/FechayHora.h"
#include <iostream>
#include <map>
#include <vector>
using namespace std;
///////// CORREGIR EL BUG DE LA PANTALLA DEL DASHBOARD AL UTILIZAR ESC PARA OCULTAR LA BARRA- pendiente
////// QUEDA PENDIENTE CORREGIR LA FUNCION DE EL MENU DE MODIFICACIONES
namespace
{
    struct MenuConAcciones
    {
        vector<pair<int, string>> visibles;
        map<int, int> acciones;
        int numero = 1;
        
        void agregar(int accion, const string& texto)
        {
            visibles.push_back(make_pair(numero, texto));
            acciones[numero] = accion;
            numero++;
        }
        
        int accionDe(int numeroElegido) const
        {
            if (numeroElegido == 0)
            {
                return 0;
            }
            
            map<int, int>::const_iterator encontrado = acciones.find(numeroElegido);
            if (encontrado == acciones.end())
            {
                return -1;
            }
            
            return encontrado->second;
        }
    };
}

void Menus::iniciarSesion()
{
    ClaseUsuarios usuarioActual;
    GestorBaseDatos login;
    Menus menuG;
    usuarioActual = login.validarUsuario();
    usuarioActual.setUsuarioLogeado(usuarioActual);
    menuG.Menugeneral();
}

void Menus::Menugeneral()
{   
    
    bool condicion = false;
    Productos productin;
    GestorBaseDatos bd;
    ClaseUsuarios altaUser;
    FechayHora fechita;

    ClaseUsuarios usuarioLogeado; 
    usuarioLogeado = ClaseUsuarios::getUsuarioLogeado();

    if (usuarioLogeado.getRolUsuario() == "Usuario_sin_rol" ||
        usuarioLogeado.getNombreUsuario() == "Usuario_sin_nombre")
    {
        cout << "Inicio de sesion cancelado. Saliendo del programa." << endl;
        return;
    }

   

    do
    {
        const string rol = usuarioLogeado.getRolUsuario();
        const bool esAdmin = (rol == "ADMINISTRADOR");
        const bool esVendedor = (rol == "VENDEDOR");
        const bool esLogistica = (rol == "LOGISTICA");

        MenuConAcciones menu;

        if (esAdmin)
        {
            menu.agregar(1, "Alta de usuario");

            const int eanPendientes = bd.contarEanPendientes();
            string etiquetaAlta = "Alta de producto";
            if (eanPendientes > 0)
            {
                etiquetaAlta += " (" + to_string(eanPendientes) + " EAN pendiente(s))";
            }
            menu.agregar(11, etiquetaAlta);
        }

        menu.agregar(2, "Mostrar Almacen");
        menu.agregar(3, "Leer producto");
        menu.agregar(5, "Buscar producto por EAN");

        if (esAdmin || esVendedor)
        {
            menu.agregar(4, "Ventas");
        }

        if (esAdmin || esLogistica)
        {
            menu.agregar(6, "Modificaciones");
        }

        if (esAdmin || esVendedor || esLogistica)
        {
            menu.agregar(7, "Historial");
        }

        if (esAdmin || esLogistica)
        {
            menu.agregar(10, "Ingreso de stock por EAN");
        }

        if (esAdmin)
        {
            menu.agregar(12, "Agregar EAN a producto existente");
            menu.agregar(14, "Consultar precio en el comparador");
            menu.agregar(15, "Eliminar producto");

            if (bd.consultarStock())
            {
                menu.agregar(16, "Comprar hoy (stock bajo)");
            }
        }
        if (esAdmin || esVendedor)
        {
            menu.agregar(17, "Caja testeo");
            menu.agregar(18, "Fecha y hora");
        }

        menu.visibles.push_back({0, "Salir del programa"});
        
        int numeroElegido = Selector::elegirOpcion("Menu General", menu.visibles);

        if (numeroElegido == Selector::CANCELADO)
        {
  
            condicion = true;
            break;
        }

        int opciones = menu.accionDe(numeroElegido);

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
        case 5:
        {
            Selector::pantallaSeccion(
                "BUSCAR PRODUCTO POR EAN",
                "Escriba el EAN a buscar | 0: cancelar");

            string eanBuscado;
            if (Entrada::leerEan("EAN a buscar (0 para cancelar): ", eanBuscado, true))
            {
                bd.buscarPorProducto(eanBuscado.c_str());
            }
            break;
        }
        case 4:
            MenuVentas();
            break;
        case 6:
            MenuModificaciones();
            break;
        case 7:
            MenuHistorial();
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

        case 14:
            bd.consultarComparador();
            break;

        case 15:
            bd.eliminarProducto();
            break;

        case 16:
            bd.generarCompraDehoy();
            break;
            
            case 17:
            bd.mostrarCaja(); 
            break; 
            
            case 18:
            fechita.cargarHora(); 
            break; 

        case 0:

            Consola::limpiarPantalla();
            cout << "SALIENDO DEL PROGRAMA:" << endl;
            Selector::establecerMenuRapido(false);
            Consola::pausa();
            Selector::establecerMenuRapido(true);
            condicion = true;
            exit(0);
            break;
        default:
            break;
        }
    } while (!condicion);
}
void Menus::MenuVentas()
{
    CajaDiaria cajita;
    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    const string rol = usuario.getRolUsuario();

    if (rol != "ADMINISTRADOR" && rol != "VENDEDOR")
    {
        return;
    }

    GestorBaseDatos bd;
    
    while (true)
    {
        Consola::limpiarPantalla();
        int opcion = Selector::elegirOpcion(
            "Ventas",
            {
                {1, "Venta individual"},
                {2, "Venta multiple"},
                {3, "Venta unificada (prueba)"},
                {4, "registro de caja"},
                {0, "Volver"}
            });

        if (opcion == Selector::CANCELADO || opcion == 0)
        {
            return;
        }

        switch (opcion)
        {
        case 1:
            bd.venderProducto();
            break;
        case 2:
            bd.venderProductoCarrito();
            break;
        case 3:
            bd.venderProductoUnificado();
            break;
        case 4:
            cajita.AperturaCaja();
            bd.guardarDatosCaja(cajita);
            break;
        default:
            cout << "Opcion incorrecta, vuelva a intentar" << endl;
            break;
        }
    }
}

void Menus::MenuModificaciones()
{
    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    const string rol = usuario.getRolUsuario();
    const bool esAdmin = (rol == "ADMINISTRADOR");
    const bool esLogistica = (rol == "LOGISTICA");

    if (!esAdmin && !esLogistica)
    {
        return;
    }

    GestorBaseDatos bd;

    while (true)
    {
        MenuConAcciones menu;

        if (esAdmin)
        {
            menu.agregar(1, "Modificar categorias");
            menu.agregar(2, "Modificar subcategorias");
        }

        if (esAdmin || esLogistica)
        {
            menu.agregar(3, "Modificar stock");
        }

        menu.visibles.push_back({0, "Volver"});

        int numeroElegido = Selector::elegirOpcion("Modificaciones", menu.visibles);

        if (numeroElegido == Selector::CANCELADO || numeroElegido == 0)
        {
            return;
        }

        int opcion = menu.accionDe(numeroElegido);

        if (opcion == 1)
        {
            bd.CategoriasMod();
        }
        else if (opcion == 2)
        {
            bd.SubcategoriasMod();
        }
        else if (opcion == 3)
        {
            bd.correccionStockGeneral();
        }
    }
}

void Menus::MenuHistorial()
{
    ClaseUsuarios usuario = ClaseUsuarios::getUsuarioLogeado();
    const string rol = usuario.getRolUsuario();
    const bool esAdmin = (rol == "ADMINISTRADOR");
    const bool esVendedor = (rol == "VENDEDOR");
    const bool esLogistica = (rol == "LOGISTICA");

    if (!esAdmin && !esVendedor && !esLogistica)
    {
        return;
    }

    GestorBaseDatos bd;

    while (true)
    {
        MenuConAcciones menu;

        if (esAdmin || esVendedor)
        {
            menu.agregar(1, "Ver historial de ventas");
            menu.agregar(2, "Ver ultima venta");
            menu.agregar(3, "Ver ultimo detalle");
            menu.agregar(4, "Ver ultimo pago");
        }

        if (esAdmin)
        {
            menu.agregar(5, "Ver historial de compras");
        }

        if (esAdmin || esLogistica)
        {
            menu.agregar(6, "Ver movimientos de stock");
        }

        menu.visibles.push_back({0, "Volver"});

        int numeroElegido = Selector::elegirOpcion("Historiales", menu.visibles);

        if (numeroElegido == Selector::CANCELADO || numeroElegido == 0)
        {
            return;
        }

        int opcion = menu.accionDe(numeroElegido);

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
        else if (opcion == 5)
        {
            bd.compraHoyHistorial();
        }
        else if (opcion == 6)
        {
            bd.MovimientosStock();
        }
    }
}

