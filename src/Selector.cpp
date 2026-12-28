#include "../include/Selector.h"
#include "../include/Consola.h"
#include "../include/rlutil.h"
#include "../include/ClaseUsuarios.h"
#include "../include/GestorBaseDatos.h"
#include "../include/FechayHora.h"
#include "../include/Productos.h"
#include "../include/Menus.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <windows.h>
using namespace std;

namespace
{
    bool menuRapidoActivo = true;

    struct RespaldoPantalla
    {
        HANDLE salida = INVALID_HANDLE_VALUE;
        COORD origen{0, 0};
        COORD tamano{0, 0};
        SMALL_RECT region{0, 0, 0, 0};
        vector<CHAR_INFO> datos;
        COORD cursor{0, 0};
        bool valido = false;

        void guardar()
        {
            salida = GetStdHandle(STD_OUTPUT_HANDLE);

            CONSOLE_SCREEN_BUFFER_INFO info;
            if (salida == INVALID_HANDLE_VALUE ||
                !GetConsoleScreenBufferInfo(salida, &info))
            {
                return;
            }

            origen.X = info.srWindow.Left;
            origen.Y = info.srWindow.Top;
            tamano.X = static_cast<SHORT>(info.srWindow.Right - info.srWindow.Left + 1);
            tamano.Y = static_cast<SHORT>(info.srWindow.Bottom - info.srWindow.Top + 1);
            region = info.srWindow;

            datos.resize(static_cast<size_t>(tamano.X) * static_cast<size_t>(tamano.Y));

            SMALL_RECT leida = region;
            if (ReadConsoleOutput(salida, datos.data(), tamano, origen, &leida))
            {
                cursor = info.dwCursorPosition;
                valido = true;
            }
        }

        void restaurar()
        {
            if (!valido)
            {
                return;
            }

            SMALL_RECT escritura = region;
            WriteConsoleOutput(salida, datos.data(), tamano, origen, &escritura);
            SetConsoleCursorPosition(salida, cursor);
        }
    };

    bool detectarConsola()
    {
        static int resultado = -1;

        if (resultado < 0)
        {
            HANDLE entrada = GetStdHandle(STD_INPUT_HANDLE);
            DWORD modo = 0;
            bool esConsola = (entrada != INVALID_HANDLE_VALUE) &&
                             (entrada != NULL) &&
                             (GetConsoleMode(entrada, &modo) != 0);
            resultado = esConsola ? 1 : 0;
        }

        return resultado == 1;
    }

    void prepararColores()
    {
        static bool listo = false;

        if (!listo)
        {
            rlutil::saveDefaultColor();
            listo = true;
        }
    }

    void limpiarPantalla()
    {
        if (Selector::hayConsola())
        {
            cout.flush();
            rlutil::cls();
        }
    }

    int traducirTecla(int tecla)
    {
        switch (tecla)
        {
            case rlutil::KEY_UP:     return Selector::TECLA_ARRIBA;
            case rlutil::KEY_DOWN:   return Selector::TECLA_ABAJO;
            case rlutil::KEY_LEFT:   return Selector::TECLA_IZQUIERDA;
            case rlutil::KEY_RIGHT:  return Selector::TECLA_DERECHA;
            case rlutil::KEY_ENTER:  return Selector::TECLA_ENTER;
            case rlutil::KEY_ESCAPE: return Selector::TECLA_ESCAPE;
            case rlutil::KEY_PGUP:   return Selector::TECLA_PGUP;
            case rlutil::KEY_PGDOWN: return Selector::TECLA_PGDOWN;
            default:                 return tecla;
        }
    }

    int digitoDeTecla(int tecla)
    {
        if (tecla >= '0' && tecla <= '9')
        {
            return tecla - '0';
        }
        if (tecla >= rlutil::KEY_NUMPAD1 && tecla <= rlutil::KEY_NUMPAD9)
        {
            return tecla - rlutil::KEY_NUMPAD1 + 1;
        }
        if (tecla == rlutil::KEY_NUMPAD0)
        {
            return 0;
        }
        return -1;
    }

    int dibujarTitulo(const string& titulo, const string& ayuda)
    {
        ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
        bool hayUsuario = !usuarioActual.getNombreUsuario().empty() &&
                          usuarioActual.getRolUsuario() != "Usuario_sin_rol";

        bool stockBajo = false;
        GestorBaseDatos bd;

        if (bd.consultarStock() == true)
        {
            stockBajo = true;
        }

        limpiarPantalla();
        Consola::mostrarCursor();

        if (!Selector::hayConsola())
        {
            cout << "========================================================" << endl;
            cout << " " << titulo << endl;
            if (hayUsuario)
            {
                cout << "Usuario Actual: " << usuarioActual.getNombreUsuario() << " " << usuarioActual.getApellidoUsuario() << endl;
                cout << "Rol: " << usuarioActual.getRolUsuario() << endl;
            }
            if (stockBajo == true && usuarioActual.getRolUsuario() == "ADMINISTRADOR")
            {
                cout << "Se detecto un producto bajo en stock, desea generar la compra de hoy?" << endl;
            }
            else if (stockBajo == true && usuarioActual.getRolUsuario() == "VENDEDOR")
            {
                cout << "Hay productos con stock bajo. Avisa al Administrador." << endl;
            }
            else if (stockBajo == true && usuarioActual.getRolUsuario() == "LOGISTICA")
            {
                cout << "Hay productos con stock bajo." << endl;
            }
            cout << "========================================================" << endl;
            cout << " " << ayuda << endl << endl;
            return 0;
        }

        int ancho = Consola::ancho();
        int alto = Consola::alto();

        Consola::linea(1);

        string usuario = hayUsuario
            ? "USUARIO: " + usuarioActual.getNombreUsuario() + " " + usuarioActual.getApellidoUsuario()
            : "";
        FechayHora fechaActual;
        fechaActual.actualizarAhora();
        string fecha = "FECHA: " + fechaActual.getFechaHoraFormateada();

        string lineaUsuario = usuario;
        if (!lineaUsuario.empty() && !fecha.empty())
        {
            lineaUsuario += "   ";
        }
        lineaUsuario += fecha;
        Consola::textoCentrado(2, Consola::recortar(lineaUsuario, ancho - 4));

        string rol = hayUsuario ? "ROL: " + usuarioActual.getRolUsuario() : "";
        string lineaEstado = rol;
        if (!lineaEstado.empty())
        {
            lineaEstado += "   ";
        }
        lineaEstado += string("STOCK BAJO: ") + (stockBajo ? "SI" : "NO");
        Consola::textoCentrado(3, Consola::recortar(lineaEstado, ancho - 4));

        vector<string> lineasTitulo;
        size_t inicioTitulo = 0;
        while (inicioTitulo <= titulo.size())
        {
            size_t finTitulo = titulo.find('\n', inicioTitulo);
            if (finTitulo == string::npos)
            {
                lineasTitulo.push_back(titulo.substr(inicioTitulo));
                break;
            }
            lineasTitulo.push_back(titulo.substr(inicioTitulo, finTitulo - inicioTitulo));
            inicioTitulo = finTitulo + 1;
        }

        int maxLineasTitulo = alto - 13;
        if (maxLineasTitulo < 1)
        {
            maxLineasTitulo = 1;
        }

        int fila = 4;
        for (size_t i = 0;
             i < lineasTitulo.size() && (int)i < maxLineasTitulo && fila <= alto - 3;
             i++, fila++)
        {
            Consola::textoCentrado(fila, Consola::recortar(lineasTitulo[i], ancho - 4));
        }

        if (fila <= alto - 2)
        {
            Consola::linea(fila);
            fila++;
        }

        if (stockBajo && hayUsuario && fila <= alto - 3)
        {
            string aviso = (usuarioActual.getRolUsuario() == "ADMINISTRADOR")
                ? "Hay productos con stock bajo. Revisa Comprar hoy."
                : "Hay productos con stock bajo.";
            Consola::textoCentrado(fila, Consola::recortar(aviso, ancho - 4));
            fila++;
        }

        int filaOpciones = fila + 1;
        if (filaOpciones > alto - 4)
        {
            filaOpciones = alto - 4;
        }
        if (filaOpciones < 7)
        {
            filaOpciones = 7;
        }

        if (alto > 2)
        {
            string ayudaCompleta = ayuda;
            if (menuRapidoActivo)
            {
                if (!ayudaCompleta.empty())
                {
                    ayudaCompleta += "   |   ";
                }
                ayudaCompleta += "Menu rapido: T";
            }

            Consola::linea(alto - 1);
            Consola::textoCentrado(alto, Consola::recortar(ayudaCompleta, ancho - 4));
        }

        Consola::establecerFilaEntrada(filaOpciones);
        Consola::reiniciarDeteccionTamano();
        return filaOpciones;
    }
    bool lineaANumero(const string& linea, int& numero)
    {
        if (linea.empty())
        {
            return false;
        }

        char* fin = 0;
        long valor = strtol(linea.c_str(), &fin, 10);

        if (fin == linea.c_str() || *fin != '\0')
        {
            return false;
        }

        numero = static_cast<int>(valor);
        return true;
    }

    int devolverSeleccion(int valor)
    {
        Consola::prepararEntrada();
        return valor;
    }
    struct entradaMixta
{
    int tecla = 0;
    bool esClick = false;
    int x = 0;
    int y = 0;

};
entradaMixta leerEntradaMixta()
{
    HANDLE entrada = GetStdHandle(STD_INPUT_HANDLE);
    DWORD modoOriginal = 0;
    GetConsoleMode(entrada,&modoOriginal); 
    DWORD modoNuevo = (modoOriginal | ENABLE_MOUSE_INPUT | ENABLE_EXTENDED_FLAGS) & ~ENABLE_QUICK_EDIT_MODE;
    SetConsoleMode(entrada,modoNuevo);
    INPUT_RECORD registro;
    DWORD leidos= 0;

    while (true)
    {
        if (!ReadConsoleInput(entrada, &registro, 1, &leidos) || leidos == 0)
        {
            continue;
        }
        if (registro.EventType == MOUSE_EVENT)
        {
            const auto &m = registro.Event.MouseEvent;
            if(m.dwEventFlags == 0 && (m.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED))
            {
                SetConsoleMode(entrada,modoOriginal);
                entradaMixta res;
                res.esClick = true;
                res.x = m.dwMousePosition.X + 1;
                res.y = m.dwMousePosition.Y + 1;
                return res;
            }
        }

        if(registro.EventType == KEY_EVENT && registro.Event.KeyEvent.bKeyDown)
        {
            WORD vk = registro.Event.KeyEvent.wVirtualKeyCode;
            char ascii = registro.Event.KeyEvent.uChar.AsciiChar;

            if(vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU)
            {
                continue;
            }

            SetConsoleMode(entrada,modoOriginal);

            entradaMixta res;

            if (vk == VK_UP)          res.tecla = Selector::TECLA_ARRIBA;
            else if (vk == VK_DOWN)   res.tecla = Selector::TECLA_ABAJO;
            else if (vk == VK_RETURN) res.tecla = Selector::TECLA_ENTER;
            else if (vk == VK_ESCAPE) res.tecla = Selector::TECLA_ESCAPE;
            else if (ascii != 0)      res.tecla = static_cast<unsigned char>(ascii);

            return res;
        }
    }

} 
}

namespace Selector
{

bool hayConsola()
{
    return detectarConsola();
}

void establecerMenuRapido(bool habilitado)
{
    menuRapidoActivo = habilitado;
}

bool menuRapidoHabilitado()
{
    return menuRapidoActivo;
}

void colorResaltado(bool activo)
{
    if (!hayConsola())
    {
        return;
    }

    prepararColores();

    if (activo)
    {
        rlutil::setColor(rlutil::LIGHTCYAN);
    }
    else
    {
        rlutil::resetColor();
    }
}

int leerTecla()
{
    while (true)
    {
        if (hayConsola())
        {
            while (true)
            {
                if (Consola::cambioDeTamano())
                {
                    return TECLA_REDIMENSION;
                }

                if (!_kbhit())
                {
                    Sleep(50);
                    continue;
                }

                int tecla = traducirTecla(rlutil::getkey());

                if (menuRapidoHabilitado() && (tecla == 't' || tecla == 'T'))
                {
                    barraLateralGlobal();
                    Consola::reiniciarDeteccionTamano();
                    continue;
                }

                return tecla;
            }
        }

        string linea;

        if (!getline(cin, linea))
        {
            return TECLA_FIN;
        }

        if (linea.empty())
        {
            continue;
        }

        return static_cast<unsigned char>(linea[0]);
    }
}

int pantallaSeccion(const string& titulo, const string& ayuda)
{
    int fila = dibujarTitulo(titulo, ayuda);
    if (hayConsola())
    {
        Consola::textoEn(1, fila, "");
    }
    Consola::establecerFilaEntrada(fila);
    return fila;
}

int elegirOpcion(const string& titulo, const vector<pair<int, string>>& opciones)
{
    if (opciones.empty())
    {
        return devolverSeleccion(CANCELADO);
    }

    if (!hayConsola())
    {
        while (true)
        {
            dibujarTitulo(titulo, "Elija una opcion escribiendo el numero:");

            for (size_t i = 0; i < opciones.size(); i++)
            {
                cout << "  " << opciones[i].first << " - " << opciones[i].second << endl;
            }

            cout << endl << "Opcion: ";

            string linea;

            if (!getline(cin, linea))
            {
                return devolverSeleccion(CANCELADO);
            }

            if (linea.empty())
            {
                continue;
            }

            int valor = 0;
            if (lineaANumero(linea, valor))
            {
                for (size_t i = 0; i < opciones.size(); i++)
                {
                    if (opciones[i].first == valor)
                    {
                        return devolverSeleccion(valor);
                    }
                }
            }

            cout << "Opcion invalida." << endl;
        }
    }

    prepararColores();
    int seleccion = 0;
    string idEscrito;
    int totalOpciones = (int)opciones.size();
    if (totalOpciones == 0)
    {
        return devolverSeleccion(CANCELADO);
    }

    int filaInicio = 0;
    int ancho = 0;
    int alto = 0;
    int filasDisponibles = 1;
    int columnas = 1;
    int anchoColumna = 12;
    int anchoMax = 0;
    int xBase = 2;
    int filaEntradaMenu = 7;

    auto recalcularLayout = [&]()
    {
        filaInicio = dibujarTitulo(titulo, "Flechas: mover | Escribi numero | Enter: elegir | Pantalla completa: F");
        ancho = Consola::ancho();
        alto = Consola::alto();

        filasDisponibles = alto - filaInicio - 2;
        if (filasDisponibles < 1)
        {
            filasDisponibles = 1;
        }

        columnas = (totalOpciones + filasDisponibles - 1) / filasDisponibles;
        if (columnas < 1)
        {
            columnas = 1;
        }

        anchoColumna = ancho / columnas;
        if (anchoColumna < 12)
        {
            anchoColumna = 12;
        }

        anchoMax = 0;
        for (auto& opcion : opciones)
        {
            string texto = to_string(opcion.first) + "- " + opcion.second;
            int largo = Consola::largoVisible(texto) + 2;
            if (largo > anchoMax)
            {
                anchoMax = largo;
            }
        }

        xBase = 2;
        if (columnas == 1)
        {
            xBase = (ancho - anchoMax) / 2;
            if (xBase < 2)
            {
                xBase = 2;
            }
        }

        int filasUsadas = std::min(totalOpciones, filasDisponibles);
        filaEntradaMenu = filaInicio + filasUsadas + 1;
        if (filaEntradaMenu > alto - 2)
        {
            filaEntradaMenu = alto - 2;
        }
        if (filaEntradaMenu <= filaInicio)
        {
            filaEntradaMenu = filaInicio + 1;
        }

        if (seleccion >= totalOpciones)
        {
            seleccion = totalOpciones - 1;
        }
    };

    recalcularLayout();

    while (true)
    {
        for (int i = 0; i < totalOpciones; i++)
        {
            int fila = i % filasDisponibles;
            int columna = i / filasDisponibles;
            int x = xBase + columna * anchoColumna;
            int y = filaInicio + fila;

            string texto = (i == seleccion ? "> " : "  ")
                         + to_string(opciones[i].first) + "- " + opciones[i].second;
            texto = Consola::recortar(texto, anchoColumna - 2);

            if (i == seleccion)
            {
                rlutil::setColor(rlutil::LIGHTCYAN);
            }

            Consola::textoEn(x, y, texto);

            if (i == seleccion)
            {
                rlutil::resetColor();
            }
        }

        Consola::textoEn(1, filaEntradaMenu, string(ancho - 1, ' '));
        Consola::textoCentrado(filaEntradaMenu, "Opcion: " + idEscrito + "");

        int tecla = leerTecla();

        if (tecla == TECLA_REDIMENSION)
        {
            idEscrito.clear();
            recalcularLayout();
            continue;
        }

        if (tecla == TECLA_ARRIBA)
        {
            idEscrito.clear();
            seleccion = (seleccion + (int)opciones.size() - 1) % (int)opciones.size();
        }
        else if (tecla == TECLA_ABAJO)
        {
            idEscrito.clear();
            seleccion = (seleccion + 1) % (int)opciones.size();
        }
        else if (tecla == TECLA_ENTER)
        {
            if (idEscrito.empty())
            {
                return devolverSeleccion(opciones[seleccion].first);
            }

            int id = 0;
            if (lineaANumero(idEscrito, id))
            {
                for (size_t i = 0; i < opciones.size(); i++)
                {
                    if (opciones[i].first == id)
                    {
                        return devolverSeleccion(id);
                    }
                }
            }

            idEscrito.clear();
        }
        else if (tecla == 8 || tecla == 127)
        {
            if (!idEscrito.empty())
            {
                idEscrito.erase(idEscrito.size() - 1);
            }
        }
        else if (tecla == TECLA_ESCAPE || tecla == TECLA_FIN)
        {
            return devolverSeleccion(CANCELADO);
        }
        else
        {
            int digito = digitoDeTecla(tecla);

            if (digito >= 0)
            {
                idEscrito += (char)('0' + digito);

                bool existeExacta = false;
                bool hayMasLargo = false;

                for (size_t i = 0; i < opciones.size(); i++)
                {
                    string id = to_string(opciones[i].first);
                    if (id == idEscrito)
                    {
                        existeExacta = true;
                    }
                    if (id.size() > idEscrito.size() &&
                        id.rfind(idEscrito, 0) == 0)
                    {
                        hayMasLargo = true;
                    }
                }

                if (existeExacta && !hayMasLargo)
                {
                    int id = 0;
                    if (lineaANumero(idEscrito, id))
                    {
                        return devolverSeleccion(id);
                    }
                }
            }
        }
    }
}

bool confirmar(const string& pregunta, bool porDefecto)
{
    Consola::prepararEntrada();

    if (!hayConsola())
    {
        while (true)
        {
            cout << pregunta << " (s/n): ";

            string linea;

            if (!getline(cin, linea))
            {
                return false;
            }

            if (linea.empty())
            {
                continue;
            }

            if (linea[0] == 's' || linea[0] == 'S')
            {
                return true;
            }
            if (linea[0] == 'n' || linea[0] == 'N')
            {
                return false;
            }

            cout << "Responda s o n." << endl;
        }
    }

    prepararColores();
    int seleccion = porDefecto ? 0 : 1;

    int fila = 1;
    CONSOLE_SCREEN_BUFFER_INFO infoConfirmacion;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &infoConfirmacion))
    {
        fila = infoConfirmacion.dwCursorPosition.Y - infoConfirmacion.srWindow.Top + 1;
    }
    if (fila < 1)
    {
        fila = 1;
    }
    if (fila > Consola::alto() - 1)
    {
        fila = Consola::alto() - 1;
    }

    auto terminar = [&](bool valor)
    {
        int siguiente = std::min(fila + 1, Consola::alto());
        Consola::textoEn(1, siguiente, "");
        return valor;
    };

    while (true)
    {
        string opcionSi = (seleccion == 0) ? "[ Si ]" : "  Si  ";
        string opcionNo = (seleccion == 1) ? "[ No ]" : "  No  ";
        string texto = pregunta + "  (s/n)   " + opcionSi + "   " + opcionNo + "   |   Menu rapido: T";
        texto = Consola::recortar(texto, Consola::ancho() - 4);

        Consola::textoEn(1, fila, string(Consola::ancho(), ' '));
        Consola::textoCentrado(fila, texto);
        Consola::reiniciarDeteccionTamano();

        int tecla = leerTecla();

        if (tecla == TECLA_REDIMENSION)
        {
            if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &infoConfirmacion))
            {
                fila = infoConfirmacion.dwCursorPosition.Y - infoConfirmacion.srWindow.Top + 1;
            }
            if (fila < 1)
            {
                fila = 1;
            }
            if (fila > Consola::alto() - 1)
            {
                fila = Consola::alto() - 1;
            }
            continue;
        }

        if (tecla == TECLA_ARRIBA || tecla == TECLA_ABAJO ||
            tecla == TECLA_IZQUIERDA || tecla == TECLA_DERECHA)
        {
            seleccion = 1 - seleccion;
        }
        else if (tecla == TECLA_ENTER)
        {
            return terminar(seleccion == 0);
        }
        else if (tecla == 's' || tecla == 'S')
        {
            return terminar(true);
        }
        else if (tecla == 'n' || tecla == 'N')
        {
            return terminar(false);
        }
        else if (tecla == TECLA_ESCAPE || tecla == TECLA_FIN)
        {
            return terminar(false);
        }
    }
}

int elegirDeLista(const string& titulo, const vector<pair<int, string>>& items)
{
    if (items.empty())
    {
        return devolverSeleccion(CANCELADO);
    }

    if (!hayConsola())
    {
        while (true)
        {
            dibujarTitulo(titulo, "Escriba el ID y presione Enter (0 para cancelar):");

            for (size_t i = 0; i < items.size(); i++)
            {
                cout << "  ID " << items[i].first << " | " << items[i].second << endl;
            }

            cout << endl << "ID: ";

            string linea;

            if (!getline(cin, linea))
            {
                return devolverSeleccion(CANCELADO);
            }

            if (linea.empty())
            {
                continue;
            }

            int id = 0;
            if (!lineaANumero(linea, id))
            {
                cout << "ID invalido." << endl;
                continue;
            }

            if (id == 0)
            {
                return devolverSeleccion(CANCELADO);
            }

            for (size_t i = 0; i < items.size(); i++)
            {
                if (items[i].first == id)
                {
                    return devolverSeleccion(id);
                }
            }

            cout << "No existe un item con el ID " << id << "." << endl;
        }
    }

    prepararColores();
    int altoPantalla = Consola::alto();
    int POR_PAGINA = std::max(1, std::min(40, altoPantalla - 10));

    int total = (int)items.size();
    int paginas = (total + POR_PAGINA - 1) / POR_PAGINA;
    int seleccion = 0;
    string idEscrito = "";
    string aviso = "";

    int filaInicio = 0;
    int alto = 0;
    int ancho = 0;
    int paginaAnterior = -1;

    auto recalcularLayout = [&]()
    {
        altoPantalla = Consola::alto();
        POR_PAGINA = std::max(1, std::min(40, altoPantalla - 10));
        paginas = (total + POR_PAGINA - 1) / POR_PAGINA;
        if (paginas < 1)
        {
            paginas = 1;
        }

        filaInicio = dibujarTitulo(titulo, "Flechas: mover | Enter: elegir | Escribi el ID | 0: cancelar");
        alto = Consola::alto();
        ancho = Consola::ancho();
        paginaAnterior = -1;

        if (seleccion >= total)
        {
            seleccion = total - 1;
        }
    };

    recalcularLayout();

    while (true)
    {
        int pagina = seleccion / POR_PAGINA;
        int inicio = pagina * POR_PAGINA;
        int fin = inicio + POR_PAGINA;
        if (fin > total)
        {
            fin = total;
        }

        if (pagina != paginaAnterior)
        {
            for (int filaLimpia = filaInicio; filaLimpia <= alto - 2; filaLimpia++)
            {
                Consola::textoEn(1, filaLimpia, string(ancho - 1, ' '));
            }
            paginaAnterior = pagina;
        }

        for (int i = inicio; i < fin; i++)
        {
            string texto = (i == seleccion ? " > ID " : "   ID ")
                         + to_string(items[i].first) + " | " + items[i].second;
            texto = Consola::recortar(texto, Consola::ancho() - 4);

            if (i == seleccion)
            {
                rlutil::setColor(rlutil::LIGHTCYAN);
            }

            Consola::textoCentrado(filaInicio + (i - inicio), texto);

            if (i == seleccion)
            {
                rlutil::resetColor();
            }
        }

        int fila = filaInicio + (fin - inicio) + 1;

        for (int filaLimpia = fila; filaLimpia <= alto - 2; filaLimpia++)
        {
            Consola::textoEn(1, filaLimpia, string(ancho - 1, ' '));
        }

        if (fila < alto - 1)
        {
            string paginaTexto = " Pagina " + to_string(pagina + 1) + " de " + to_string(paginas)
                               + " | Total: " + to_string(total);
            Consola::textoCentrado(fila, paginaTexto);
            fila++;
        }

        if (fila < alto - 1)
        {
            Consola::textoCentrado(fila, " ID: " + idEscrito + "_");
            fila++;
        }

        if (!aviso.empty() && fila < alto - 1)
        {
            Consola::textoCentrado(fila, Consola::recortar(" " + aviso, Consola::ancho() - 4));
        }

        int tecla = leerTecla();

        if (tecla == TECLA_REDIMENSION)
        {
            idEscrito.clear();
            recalcularLayout();
            continue;
        }

        if (tecla == TECLA_ARRIBA)
        {
            seleccion = (seleccion == 0) ? (total - 1) : (seleccion - 1);
        }
        else if (tecla == TECLA_ABAJO)
        {
            seleccion = (seleccion + 1) % total;
        }
        else if (tecla == TECLA_IZQUIERDA || tecla == TECLA_PGUP)
        {
            int nueva = (pagina - 1) * POR_PAGINA;
            if (nueva < 0)
            {
                nueva = 0;
            }
            seleccion = nueva;
        }
        else if (tecla == TECLA_DERECHA || tecla == TECLA_PGDOWN)
        {
            int nueva = (pagina + 1) * POR_PAGINA;
            if (nueva > total - 1)
            {
                nueva = total - 1;
            }
            seleccion = nueva;
        }
        else if (tecla == TECLA_ENTER)
        {
            if (idEscrito.empty())
            {
                return devolverSeleccion(items[seleccion].first);
            }

            int id = atoi(idEscrito.c_str());
            for (size_t i = 0; i < items.size(); i++)
            {
                if (items[i].first == id)
                {
                    return devolverSeleccion(id);
                }
            }

            aviso = "No existe un item con el ID " + idEscrito + ".";
            idEscrito = "";
        }
        else if (tecla == 8 || tecla == 127)
        {
            if (!idEscrito.empty())
            {
                idEscrito.erase(idEscrito.size() - 1);
            }
        }
        else if (tecla == TECLA_ESCAPE || tecla == TECLA_FIN)
        {
            return devolverSeleccion(CANCELADO);
        }
        else
        {
            int digito = digitoDeTecla(tecla);

            if (digito >= 0)
            {
                if (idEscrito.empty() && digito == 0)
                {
                    return devolverSeleccion(CANCELADO);
                }
                idEscrito += (char)('0' + digito);
                aviso = "";
            }
        }
    }
}


int barraLateral(const string& titulo, const vector<pair<int, string>>& opciones, const vector<string>& resumen)
{
    if (opciones.empty())
    {
        return devolverSeleccion(CANCELADO);
    }
    if (!hayConsola())
    {
        return elegirOpcion(titulo + " (SIN BARRA)", opciones);
    }

    prepararColores(); // <--- Agregado para inicializar colores

    int filaInicio = 0;
    int ancho = 0;
    int alto = 0;
    int filaFin = 0;
    int anchoBarra = 26;
    int totalOpciones = static_cast<int>(opciones.size());
    int seleccion = 0;
    bool abierta = true;

    auto recalcularLayout = [&]()
    {
        filaInicio = dibujarTitulo(titulo, "Flechas/Clic: mover | Enter: elegir | Tab/Clic: abrir/cerrar | Esc: salir");
        ancho = Consola::ancho();
        alto = Consola::alto();
        filaFin = alto - 2;
        anchoBarra = std::max(26, std::min(34, ancho / 3));

        if (seleccion >= totalOpciones)
        {
            seleccion = totalOpciones - 1;
        }
    };

    recalcularLayout();

    while (true)
    {
        string blanco(ancho - 1, ' ');
        for (int y = filaInicio; y <= filaFin; y++)
        {
            Consola::textoEn(1, y, blanco);
        }

        if (!abierta)
        {
            rlutil::setColor(rlutil::YELLOW);
            Consola::textoEn(2, filaInicio, "[ = Menu ]");
            rlutil::resetColor();
        }
        else
        {
            rlutil::setColor(rlutil::YELLOW);
            Consola::textoEn(2, filaInicio, "[ X Cerrar ]");
            rlutil::resetColor();

            for (int i = 0; i < totalOpciones; i++)
            {
                int y = filaInicio + 2 + i;
                if (y > filaFin)
                {
                    break;
                }

                string texto = (i == seleccion ? "> " : "  ")
                                  + to_string(opciones[i].first) + "- " + opciones[i].second;
                texto = Consola::recortar(texto, anchoBarra - 3);

                if (i == seleccion)
                {
                    rlutil::setColor(rlutil::LIGHTCYAN);
                }
                Consola::textoEn(2, y, texto);
                if (i == seleccion)
                {
                    rlutil::resetColor();
                }
            }

            for (int y = filaInicio; y <= filaFin; y++)
            {
                Consola::textoEn(anchoBarra, y, "|");
            }
        }

        int xDerecha = abierta ? (anchoBarra + 3) : 4;
        int anchoDerecha = ancho - xDerecha - 2;

        if (anchoDerecha > 10)
        {
            string tituloPanel = "SECCION ACTIVA: " + opciones[seleccion].second;
            Consola::textoEn(xDerecha, filaInicio, Consola::recortar(tituloPanel, anchoDerecha));
            Consola::textoEn(xDerecha, filaInicio + 1, string(std::min(anchoDerecha, 45), '-'));

            int filaResumen = filaInicio + 3;
            for (const auto& linea : resumen)
            {
                if (filaResumen > filaFin)
                {
                    break;
                }
                Consola::textoEn(xDerecha, filaResumen, Consola::recortar(linea, anchoDerecha));
                filaResumen++;
            }

            if (filaResumen <= filaFin)
            {
                Consola::textoEn(xDerecha, filaResumen,
                    Consola::recortar("Presione Enter o haga clic en la opcion para ingresar.", anchoDerecha));
            }
        }

        entradaMixta ev = leerEntradaMixta(); // <--- Corregido: EntradaMixta con E mayúscula

        if (ev.tecla == TECLA_REDIMENSION)
        {
            recalcularLayout();
            continue;
        }

        if (ev.esClick) // <--- Corregido: esClic sin 'k'
        {
            // <--- Corregido: filaInicio en vez de filaFin
            if (ev.y == filaInicio && ev.x >= 2 && ev.x <= 14)
            {
                abierta = !abierta;
            }
            else if (abierta && ev.x >= 2 && ev.x < anchoBarra)
            {
                int indiceClick = ev.y - (filaInicio + 2);
                if (indiceClick >= 0 && indiceClick < totalOpciones)
                {
                    return devolverSeleccion(opciones[indiceClick].first);
                }
            }
        }
        else
        {
            if (ev.tecla == '\t')
            {
                abierta = !abierta; // <--- Corregido: un solo '=' para asignar
            }
            else if (ev.tecla == TECLA_ARRIBA)
            {
                seleccion = (seleccion + totalOpciones - 1) % totalOpciones;
            }
            else if (ev.tecla == TECLA_ABAJO)
            {
                seleccion = (seleccion + 1) % totalOpciones;
            }
            else if (ev.tecla == TECLA_ENTER)
            {
                return devolverSeleccion(opciones[seleccion].first);
            }
            else if (ev.tecla == TECLA_ESCAPE || ev.tecla == TECLA_FIN)
            {
                return devolverSeleccion(CANCELADO);
            }
        }
    }

    return 0;
}

int barraLateralOverlayInterno(const string& titulo, const vector<pair<int, string>>& opciones)
{
    if (opciones.empty())
    {
        return CANCELADO;
    }
    if (!hayConsola())
    {
        return elegirOpcion(titulo + " (SIN BARRA)", opciones);
    }

    prepararColores();

    int ancho = 0;
    int alto = 0;
    int anchoBarra = 22;
    const int filaInicio = 5;
    int filaFin = 0;
    const int totalOpciones = static_cast<int>(opciones.size());
    int seleccion = 0;

    auto recalcularLayout = [&]()
    {
        ancho = Consola::ancho();
        alto = Consola::alto();
        anchoBarra = std::max(22, std::min(34, ancho / 3));
        filaFin = alto - 3;
        if (filaFin < filaInicio + 6)
        {
            filaFin = filaInicio + 6;
        }

        if (seleccion >= totalOpciones)
        {
            seleccion = totalOpciones - 1;
        }
    };

    recalcularLayout();

    while (true)
    {
        for (int y = filaInicio; y <= filaFin; y++)
        {
            Consola::textoEn(1, y, string(anchoBarra, ' '));
        }

        const string bordeHorizontal(anchoBarra - 2, '-');
        Consola::textoEn(1, filaInicio, "+" + bordeHorizontal + "+");
        Consola::textoEn(1, filaFin, "+" + bordeHorizontal + "+");

        for (int y = filaInicio + 1; y < filaFin; y++)
        {
            Consola::textoEn(1, y, "|");
            Consola::textoEn(anchoBarra, y, "|");
        }

        Consola::textoEn(3, filaInicio + 1, Consola::recortar(titulo, anchoBarra - 4));
        Consola::textoEn(2, filaInicio + 2, string(anchoBarra - 2, '-'));

        for (int i = 0; i < totalOpciones; i++)
        {
            int y = filaInicio + 4 + i;
            if (y >= filaFin)
            {
                break;
            }

            string texto = (i == seleccion ? "> " : "  ")
                         + to_string(opciones[i].first) + "- " + opciones[i].second;
            texto = Consola::recortar(texto, anchoBarra - 4);

            if (i == seleccion)
            {
                rlutil::setColor(rlutil::LIGHTCYAN);
            }
            Consola::textoEn(3, y, texto);
            if (i == seleccion)
            {
                rlutil::resetColor();
            }
        }

        Consola::textoEn(3, filaFin - 1,
            Consola::recortar("T: cerrar | Enter: elegir", anchoBarra - 4));

        entradaMixta ev = leerEntradaMixta();

        if (ev.tecla == TECLA_REDIMENSION)
        {
            recalcularLayout();
            continue;
        }

        if (ev.esClick)
        {
            if (ev.x >= 2 && ev.x < anchoBarra)
            {
                int indice = ev.y - (filaInicio + 4);
                if (indice >= 0 && indice < totalOpciones)
                {
                    return devolverSeleccion(opciones[indice].first);
                }
            }
            else
            {
                return devolverSeleccion(CANCELADO);
            }
        }
        else
        {
            if (ev.tecla == TECLA_ARRIBA)
            {
                seleccion = (seleccion + totalOpciones - 1) % totalOpciones;
            }
            else if (ev.tecla == TECLA_ABAJO)
            {
                seleccion = (seleccion + 1) % totalOpciones;
            }
            else if (ev.tecla == TECLA_ENTER)
            {
                return devolverSeleccion(opciones[seleccion].first);
            }
            else if ( ev.tecla == 't' || ev.tecla == 'T')
            {
                return devolverSeleccion(CANCELADO);
            }
        }
    }
}

int barraLateralOverlay(const string& titulo, const vector<pair<int, string>>& opciones)
{
    if (!hayConsola())
    {
        return barraLateralOverlayInterno(titulo, opciones);
    }

    RespaldoPantalla respaldo;
    respaldo.guardar();

    int resultado = barraLateralOverlayInterno(titulo, opciones);

    respaldo.restaurar();
    return resultado;
}

int barraLateralGlobal()
{
    GestorBaseDatos datos;
    Menus menuP;
    Productos alta;
    ClaseUsuarios rolDeUsuario = ClaseUsuarios::getUsuarioLogeado();
    int otssiones;
    bool terminar = false;
    if (rolDeUsuario.getRolUsuario() == "ADMINISTRADOR")
    {
        while (!terminar)
        {
         otssiones = barraLateralOverlay(
            "Administrador dashboard",
            {
                {1, "Ir a base Almacen"},
                {2, "Ir a ventas"},
                {3, "Ir a modificar stock"},
                {4, "Ir a agregar EAN"},
                {5, "Ir a eliminar producto"},
                {0, "Ir a menu principal"}
            });
            switch (otssiones)
            {
                case 1:
                datos.AlmacenInventario();
                terminar = true;
                break;
                case 2:
                limpiarPantalla();
                datos.venderProducto();
                break;
                case 3:
                limpiarPantalla();
                datos.correccionStockGeneral();
                terminar = true;
                break;
                case 4:
                limpiarPantalla();
                datos.AgregarEanAProductoDesdeMenu();
                terminar = true;
                break;
                case 5:
                limpiarPantalla();
                datos.eliminarProducto();
                terminar = true;
                break;
                case 0:  
                menuP.Menugeneral();
                terminar = true;
                break;
            default:
            return 0;
            break;
            
        }
        
    } 
    
 }//// fin del if de el administrador

 if (rolDeUsuario.getRolUsuario() == "VENDEDOR")
 {
     while (!terminar)
        {
         otssiones = barraLateralOverlay(
            "Vendedor dashboard",
            {
                {1, "Ir a vender producto"},
                {2, "Ir a alta de producto"},
                {3, "Ir a modificar stock"},
                {4, "Ir a agregar EAN"},
                {5, "Ir a eliminar producto"},
                {0, "Ir a menu principal"}
            });
            switch (otssiones)
            {
                case 1:
                datos.venderProducto();
                break;
                case 2:
                limpiarPantalla();
                alta.altaProducto();
                break;
                case 3:
                limpiarPantalla();
                datos.correccionStockGeneral();
                break;
                case 4:
                limpiarPantalla();
                datos.AgregarEanAProductoDesdeMenu();
                break;
                case 5:
                limpiarPantalla();
                datos.eliminarProducto();
                break;
                
                case 0:
                menuP.Menugeneral();
                break;
            default:
            return 0;
            break;
            
        }
 }
}
if (rolDeUsuario.getRolUsuario() == "LOGISTICA")
{
    while (!terminar)
    {
         otssiones = barraLateralOverlay(
            "Logistica dashboard",
            {
                {1, "Ir a base Almacen"},
                {2, "Ir a alta de producto"},
                {3, "Ir a modificar stock"},
                {4, "Ir a agregar EAN"},
                {5, "Ir a eliminar producto"},
                {0, "Ir a menu principal"}
            });
            switch (otssiones)
            {
                case 1:
                datos.AlmacenInventario();
                break;
                case 2:
                limpiarPantalla();
                alta.altaProducto();
                break;
                case 3:
                limpiarPantalla();
                datos.correccionStockGeneral();
                break;
                case 4:
                limpiarPantalla();
                datos.AgregarEanAProductoDesdeMenu();
                break;
                case 5:
                limpiarPantalla();
                datos.eliminarProducto();
                break;
                
                case 0:
                menuP.Menugeneral();
                break;
            default:
            return 0;
            break;
            }
    }
}
}////Fin de la funcion

void pruebaPantalla()
{
    HWND consoleWindow = GetConsoleWindow();
    if (consoleWindow == nullptr)
    {
        return;
    }

    LONG estilo = GetWindowLongA(consoleWindow, GWL_STYLE);
    estilo &= ~(WS_MAXIMIZEBOX | WS_SIZEBOX);
    SetWindowLongA(consoleWindow, GWL_STYLE, estilo);

    SetWindowPos(
        consoleWindow,
        nullptr,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
}
