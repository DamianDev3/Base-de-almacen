#include "../include/Selector.h"
#include "../include/Consola.h"
#include "../include/rlutil.h"
#include "../include/ClaseUsuarios.h"
#include "../include/GestorBaseDatos.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace std;

namespace
{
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
            std::cout.flush();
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
                cout << "Se genero la compra de hoy por faltante de stock" << endl;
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
        string fecha = "FECHA: " + Consola::fechaHora();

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
            Consola::linea(alto - 1);
            Consola::textoCentrado(alto, Consola::recortar(ayuda, ancho - 4));
        }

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
}

namespace Selector
{

bool hayConsola()
{
    return detectarConsola();
}

int leerTecla()
{
    if (hayConsola())
    {
        return traducirTecla(rlutil::getkey());
    }

    while (true)
    {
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

    int filaInicio = dibujarTitulo(titulo, "Flechas: mover | Escribi numero | Enter: elegir");
    int ancho = Consola::ancho();
    int alto = Consola::alto();
    int filasDisponibles = alto - filaInicio - 2;
    if (filasDisponibles < 1)
    {
        filasDisponibles = 1;
    }

    int columnas = (totalOpciones + filasDisponibles - 1) / filasDisponibles;
    if (columnas < 1)
    {
        columnas = 1;
    }

    int anchoColumna = ancho / columnas;
    if (anchoColumna < 12)
    {
        anchoColumna = 12;
    }

    int anchoMax = 0;
    for (auto& opcion : opciones)
    {
        string texto = to_string(opcion.first) + "- " + opcion.second;
        int largo = Consola::largoVisible(texto) + 2;
        if (largo > anchoMax)
        {
            anchoMax = largo;
        }
    }

    int xBase = 2;
    if (columnas == 1)
    {
        xBase = (ancho - anchoMax) / 2;
        if (xBase < 2)
        {
            xBase = 2;
        }
    }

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

        Consola::textoEn(1, alto - 2, string(ancho - 1, ' '));
        if (!idEscrito.empty())
        {
            Consola::textoCentrado(alto - 2, "ID: " + idEscrito + "_");
        }

        int tecla = leerTecla();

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
        string texto = pregunta + "  (s/n)   " + opcionSi + "   " + opcionNo;
        texto = Consola::recortar(texto, Consola::ancho() - 4);

        Consola::textoEn(1, fila, string(Consola::ancho(), ' '));
        Consola::textoCentrado(fila, texto);

        int tecla = leerTecla();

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
    const int altoPantalla = Consola::alto();
    const int POR_PAGINA = std::max(5, std::min(40, altoPantalla - 10));

    int total = (int)items.size();
    int paginas = (total + POR_PAGINA - 1) / POR_PAGINA;
    int seleccion = 0;
    string idEscrito = "";
    string aviso = "";

    int filaInicio = dibujarTitulo(titulo, "Flechas: mover | Enter: elegir | Escribi el ID | 0: cancelar");
    int alto = Consola::alto();
    int ancho = Consola::ancho();
    int paginaAnterior = -1;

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

}
