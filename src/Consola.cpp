#include "../include/Consola.h"
#include "../include/Selector.h"
#include "../include/rlutil.h"
#include <windows.h>
#include <conio.h>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <streambuf>
#include <string>
#include <vector>

namespace
{
    std::wstring aWide(const std::string& texto)
    {
        if (texto.empty())
        {
            return L"";
        }

        int largo = MultiByteToWideChar(
            CP_UTF8,
            0,
            texto.c_str(),
            static_cast<int>(texto.size()),
            nullptr,
            0);

        if (largo <= 0)
        {
            return L"";
        }

        std::wstring salida(largo, L'\0');
        MultiByteToWideChar(
            CP_UTF8,
            0,
            texto.c_str(),
            static_cast<int>(texto.size()),
            &salida[0],
            largo);

        return salida;
    }

    std::string aUtf8(const std::wstring& texto)
    {
        if (texto.empty())
        {
            return "";
        }

        int largo = WideCharToMultiByte(
            CP_UTF8,
            0,
            texto.c_str(),
            static_cast<int>(texto.size()),
            nullptr,
            0,
            nullptr,
            nullptr);

        if (largo <= 0)
        {
            return "";
        }

        std::string salida(largo, '\0');
        WideCharToMultiByte(
            CP_UTF8,
            0,
            texto.c_str(),
            static_cast<int>(texto.size()),
            &salida[0],
            largo,
            nullptr,
            nullptr);

        return salida;
    }
}

namespace
{
    struct EstadoPantallaCompleta
    {
        bool activa = false;
        bool guardada = false;
        bool bufferGuardado = false;
        HWND ventana = nullptr;
        LONG estilo = 0;
        WINDOWPLACEMENT ubicacion{};
        CONSOLE_SCREEN_BUFFER_INFO buffer{};
    };

    EstadoPantallaCompleta estadoPantallaCompleta;

    bool esConsolaDeWindows(HWND ventana)
    {
        if (ventana == nullptr || !IsWindow(ventana) || !IsWindowVisible(ventana))
        {
            return false;
        }

        char clase[64] = {0};
        if (GetClassNameA(ventana, clase, static_cast<int>(sizeof(clase))) == 0)
        {
            return false;
        }

        return std::string(clase) == "ConsoleWindowClass";
    }

    RECT rectanguloDelMonitor(HWND ventana)
    {
        RECT resultado;
        resultado.left = 0;
        resultado.top = 0;
        resultado.right = GetSystemMetrics(SM_CXSCREEN);
        resultado.bottom = GetSystemMetrics(SM_CYSCREEN);

        HMONITOR monitor = MonitorFromWindow(ventana, MONITOR_DEFAULTTONEAREST);
        if (monitor != nullptr)
        {
            MONITORINFO info{};
            info.cbSize = sizeof(MONITORINFO);
            if (GetMonitorInfoA(monitor, &info))
            {
                resultado = info.rcMonitor;
            }
        }

        return resultado;
    }

    void ajustarBufferAlTamanoVisible(HANDLE salida)
    {
        CONSOLE_SCREEN_BUFFER_INFO info;
        if (!GetConsoleScreenBufferInfo(salida, &info))
        {
            return;
        }

        SHORT ancho = static_cast<SHORT>(info.srWindow.Right - info.srWindow.Left + 1);
        SHORT alto = static_cast<SHORT>(info.srWindow.Bottom - info.srWindow.Top + 1);

        if (ancho < 20)
        {
            ancho = 20;
        }
        if (alto < 10)
        {
            alto = 10;
        }

        if (info.dwSize.X != ancho || info.dwSize.Y != alto)
        {
            COORD nuevoTamano;
            nuevoTamano.X = ancho;
            nuevoTamano.Y = alto;
            if (!SetConsoleScreenBufferSize(salida, nuevoTamano))
            {
                return;
            }
        }

        SMALL_RECT visible;
        visible.Left = 0;
        visible.Top = 0;
        visible.Right = static_cast<SHORT>(ancho - 1);
        visible.Bottom = static_cast<SHORT>(alto - 1);
        SetConsoleWindowInfo(salida, TRUE, &visible);
    }

    std::string rutaDelEjecutable()
    {
        char ruta[MAX_PATH] = {0};
        DWORD largo = GetModuleFileNameA(nullptr, ruta, MAX_PATH);
        if (largo == 0 || largo >= MAX_PATH)
        {
            return "";
        }
        return std::string(ruta, largo);
    }

    std::string rutaDeConhost()
    {
        /// En un proceso de 32 bits sobre Windows de 64 bits, System32 esta
        /// redirigido a SysWOW64 y ahi no existe conhost.exe. Sysnative es el
        /// alias que permite llegar al conhost real de 64 bits.
        char windows[MAX_PATH] = {0};
        UINT largoWindows = GetWindowsDirectoryA(windows, MAX_PATH);
        if (largoWindows > 0 && largoWindows < MAX_PATH)
        {
            std::string ruta(windows, largoWindows);
            ruta += "\\Sysnative\\conhost.exe";
            if (GetFileAttributesA(ruta.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                return ruta;
            }
        }

        char sistema[MAX_PATH] = {0};
        UINT largo = GetSystemDirectoryA(sistema, MAX_PATH);
        if (largo == 0 || largo >= MAX_PATH)
        {
            return "";
        }

        std::string ruta(sistema, largo);
        ruta += "\\conhost.exe";
        if (GetFileAttributesA(ruta.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            return "";
        }
        return ruta;
    }

    /// Windows Terminal y la terminal integrada de VS Code no exponen una
    /// ventana de consola real: no se pueden poner en fullscreen desde aca.
    /// En ese caso se abre una consola conhost propia y el proceso actual termina.
    void lanzarEnConsolaPropia()
    {
        char marcador[2] = {0};
        if (GetEnvironmentVariableA("ALMACEN_EN_CONSOLA_PROPIA", marcador, sizeof(marcador)) > 0)
        {
            return;
        }

        if (GetEnvironmentVariableA("ALMACEN_SIN_RELANZAR", nullptr, 0) > 0)
        {
            return;
        }

        /// Al depurar desde VS Code no conviene perder el proceso depurado.
        if (IsDebuggerPresent())
        {
            return;
        }

        /// Si la entrada no es una consola interactiva, no tiene sentido relanzar.
        DWORD modoEntrada = 0;
        if (!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &modoEntrada))
        {
            return;
        }

        std::string ejecutable = rutaDelEjecutable();
        std::string conhost = rutaDeConhost();
        if (ejecutable.empty() || conhost.empty())
        {
            return;
        }

        std::string linea = "\"" + conhost + "\" \"" + ejecutable + "\"";
        std::vector<char> comando(linea.begin(), linea.end());
        comando.push_back('\0');

        SetEnvironmentVariableA("ALMACEN_EN_CONSOLA_PROPIA", "1");

        STARTUPINFOA inicio{};
        inicio.cb = sizeof(inicio);
        PROCESS_INFORMATION proceso{};

        BOOL creado = CreateProcessA(
            nullptr,
            comando.data(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            nullptr,
            &inicio,
            &proceso);

        if (!creado)
        {
            SetEnvironmentVariableA("ALMACEN_EN_CONSOLA_PROPIA", nullptr);
            return;
        }

        CloseHandle(proceso.hThread);
        CloseHandle(proceso.hProcess);
        std::exit(0);
    }
}

namespace
{
    bool salidaDirecta = false;
    int filaEntrada = 1;
    int ultimoAncho = -1;
    int ultimoAlto = -1;

    class CentradoBuf : public std::streambuf
    {
    public:
        void iniciar(std::streambuf* destino)
        {
            original = destino;
        }

    protected:
        int_type overflow(int_type caracter) override
        {
            if (traits_type::eq_int_type(caracter, traits_type::eof()))
            {
                sync();
                return traits_type::not_eof(caracter);
            }

            char letra = traits_type::to_char_type(caracter);

            if (salidaDirecta)
            {
                return original ? original->sputc(letra) : caracter;
            }

            if (letra == '\r')
            {
                return caracter;
            }

            if (letra == '\n')
            {
                volcar(true);
                return caracter;
            }

            linea += letra;
            return caracter;
        }

        std::streamsize xsputn(const char* texto, std::streamsize cantidad) override
        {
            if (salidaDirecta)
            {
                return original ? original->sputn(texto, cantidad) : cantidad;
            }

            for (std::streamsize i = 0; i < cantidad; i++)
            {
                char letra = texto[i];
                if (letra == '\r')
                {
                    continue;
                }
                if (letra == '\n')
                {
                    volcar(true);
                }
                else
                {
                    linea += letra;
                }
            }

            return cantidad;
        }

        int sync() override
        {
            if (salidaDirecta)
            {
                return original ? original->pubsync() : 0;
            }

            volcar(false);
            return original ? original->pubsync() : 0;
        }

    private:
        std::streambuf* original = nullptr;
        std::string linea;

        void volcar(bool nuevaLinea)
        {
            if (linea.empty() && !nuevaLinea)
            {
                return;
            }

            escribirLinea(linea, nuevaLinea);
            linea.clear();
        }

        void escribirLinea(const std::string& texto, bool nuevaLinea)
        {
            if (original == nullptr)
            {
                return;
            }

            HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
            CONSOLE_SCREEN_BUFFER_INFO info;

            if (salida == INVALID_HANDLE_VALUE ||
                !GetConsoleScreenBufferInfo(salida, &info))
            {
                if (!texto.empty())
                {
                    original->sputn(texto.c_str(), static_cast<std::streamsize>(texto.size()));
                }
                if (nuevaLinea)
                {
                    original->sputn("\r\n", 2);
                }
                original->pubsync();
                return;
            }

            /// Si la linea anterior tenia texto y el cursor quedo a la derecha,
            /// primero bajamos para no escribir encima.
            if (nuevaLinea && !texto.empty())
            {
                int columna = info.dwCursorPosition.X - info.srWindow.Left;
                if (columna != 0)
                {
                    original->sputn("\r\n", 2);
                    original->pubsync();
                    if (!GetConsoleScreenBufferInfo(salida, &info))
                    {
                        return;
                    }
                }
            }

            int ancho = info.srWindow.Right - info.srWindow.Left + 1;
            int visible = Consola::largoVisible(texto);
            int x = (ancho - visible) / 2;
            if (x < 0)
            {
                x = 0;
            }

            COORD posicion;
            posicion.X = static_cast<SHORT>(info.srWindow.Left + x);
            posicion.Y = info.dwCursorPosition.Y;
            SetConsoleCursorPosition(salida, posicion);

            if (!texto.empty())
            {
                original->sputn(texto.c_str(), static_cast<std::streamsize>(texto.size()));
            }
            original->pubsync();

            if (nuevaLinea)
            {
                original->sputn("\r\n", 2);
                original->pubsync();
            }
        }
    };

    CentradoBuf salidaCentrada;
    std::streambuf* salidaOriginal = nullptr;
}

namespace Consola
{
    bool activarUTF8()
    {
        bool salida  = SetConsoleOutputCP(CP_UTF8) != 0;
        bool entrada = SetConsoleCP(CP_UTF8) != 0;
        return salida && entrada;
    }

    void activarSalidaCentrada()
    {
        if (salidaOriginal != nullptr)
        {
            return;
        }

        DWORD modoEntrada = 0;
        if (!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &modoEntrada))
        {
            return;
        }

        salidaOriginal = std::cout.rdbuf();
        salidaCentrada.iniciar(salidaOriginal);
        std::cout.rdbuf(&salidaCentrada);
    }

    void restaurarSalidaCentrada()
    {
        if (salidaOriginal == nullptr)
        {
            return;
        }

        std::cout.flush();
        std::cout.rdbuf(salidaOriginal);
        salidaCentrada.iniciar(nullptr);
        salidaOriginal = nullptr;
    }

    void restaurarPantalla()
    {
        if (!estadoPantallaCompleta.guardada)
        {
            return;
        }

        HWND ventana = estadoPantallaCompleta.ventana;

        if (ventana == nullptr || !IsWindow(ventana))
        {
            estadoPantallaCompleta.activa = false;
            estadoPantallaCompleta.guardada = false;
            estadoPantallaCompleta.bufferGuardado = false;
            return;
        }

        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);

        SetWindowLongA(ventana, GWL_STYLE, estadoPantallaCompleta.estilo);

        if (estadoPantallaCompleta.ubicacion.length != 0)
        {
            SetWindowPlacement(ventana, &estadoPantallaCompleta.ubicacion);
        }

        SetWindowPos(ventana, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        if (estadoPantallaCompleta.bufferGuardado && salida != INVALID_HANDLE_VALUE)
        {
            SMALL_RECT visibleOriginal = estadoPantallaCompleta.buffer.srWindow;

            /// Primero achicamos la ventana visible y despues restauramos el buffer,
            /// para que SetConsoleScreenBufferSize no falle si la ventana es mas grande.
            SetConsoleWindowInfo(salida, TRUE, &visibleOriginal);
            SetConsoleScreenBufferSize(salida, estadoPantallaCompleta.buffer.dwSize);
            SetConsoleWindowInfo(salida, TRUE, &visibleOriginal);
        }

        estadoPantallaCompleta.activa = false;
        estadoPantallaCompleta.guardada = false;
        estadoPantallaCompleta.bufferGuardado = false;
    }

    void pantallaCompleta()
    {
        if (estadoPantallaCompleta.activa)
        {
            return;
        }

        HWND ventana = GetConsoleWindow();

        /// En Windows Terminal o en la terminal integrada de VS Code no hay una
        /// ventana de consola real: se intenta abrir una consola conhost propia.
        if (!esConsolaDeWindows(ventana))
        {
            lanzarEnConsolaPropia();
            return;
        }

        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        if (salida == INVALID_HANDLE_VALUE)
        {
            return;
        }

        if (!GetConsoleScreenBufferInfo(salida, &estadoPantallaCompleta.buffer))
        {
            return;
        }

        estadoPantallaCompleta.bufferGuardado = true;
        estadoPantallaCompleta.ventana = ventana;
        estadoPantallaCompleta.estilo = GetWindowLongA(ventana, GWL_STYLE);
        estadoPantallaCompleta.ubicacion.length = static_cast<UINT>(sizeof(WINDOWPLACEMENT));
        if (!GetWindowPlacement(ventana, &estadoPantallaCompleta.ubicacion))
        {
            estadoPantallaCompleta.ubicacion.length = 0;
        }
        estadoPantallaCompleta.guardada = true;

        if (IsZoomed(ventana) || IsIconic(ventana))
        {
            ShowWindow(ventana, SW_RESTORE);
        }

        LONG estilo = estadoPantallaCompleta.estilo;
        estilo &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_BORDER | WS_DLGFRAME);
        SetWindowLongA(ventana, GWL_STYLE, estilo);

        RECT monitor = rectanguloDelMonitor(ventana);
        BOOL aplicada = SetWindowPos(
            ventana,
            HWND_TOPMOST,
            monitor.left,
            monitor.top,
            monitor.right - monitor.left,
            monitor.bottom - monitor.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW);

        if (!aplicada)
        {
            ShowWindow(ventana, SW_MAXIMIZE);
        }

        ShowWindow(ventana, SW_SHOW);
        SetForegroundWindow(ventana);
        Sleep(100);

        /// El buffer queda exactamente del tamano visible: sin scrollbars.
        ajustarBufferAlTamanoVisible(salida);

        /// Reaplicamos la posicion despues de tocar el buffer: conhost a veces
        /// recentra la ventana al cambiar el tamano de la consola.
        if (aplicada)
        {
            SetWindowPos(
                ventana,
                HWND_TOPMOST,
                monitor.left,
                monitor.top,
                monitor.right - monitor.left,
                monitor.bottom - monitor.top,
                SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }

        SetConsoleTitleA("Sistema de Almacen");

        estadoPantallaCompleta.activa = true;

        static bool restauracionRegistrada = false;
        if (!restauracionRegistrada)
        {
            std::atexit(restaurarPantalla);
            restauracionRegistrada = true;
        }

        mostrarCursor();
    }

    void limpiarPantalla()
    {
        std::cout.flush();

        DWORD modoEntrada = 0;
        if (GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &modoEntrada))
        {
            rlutil::cls();
        }

        filaEntrada = 1;
    }

    void prepararEntrada()
    {
        std::cout.flush();

        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (salida == INVALID_HANDLE_VALUE ||
            !GetConsoleScreenBufferInfo(salida, &info))
        {
            return;
        }

        int altoVisible = info.srWindow.Bottom - info.srWindow.Top + 1;
        int filaActual = info.dwCursorPosition.Y - info.srWindow.Top + 1;
        int filaSegura = filaEntrada;

        if (filaSegura > altoVisible - 1)
        {
            filaSegura = altoVisible - 1;
        }
        if (filaSegura < 1)
        {
            filaSegura = 1;
        }

        if (filaActual < filaSegura)
        {
            COORD posicion;
            posicion.X = info.srWindow.Left;
            posicion.Y = static_cast<SHORT>(info.srWindow.Top + filaSegura - 1);
            SetConsoleCursorPosition(salida, posicion);
            return;
        }

        if ((info.dwCursorPosition.X - info.srWindow.Left) != 0)
        {
            std::cout << std::endl;
        }
    }

    void establecerFilaEntrada(int fila)
    {
        if (fila < 1)
        {
            fila = 1;
        }
        filaEntrada = fila;
    }

    void pausa()
    {
        DWORD modoEntrada = 0;
        if (GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &modoEntrada))
        {
            bool menuRapido = Selector::menuRapidoHabilitado();
            std::string avisoPausa = "Presione una tecla para continuar";
            if (menuRapido)
            {
                avisoPausa += " | Menu rapido: T";
            }

            while (true)
            {
                int anchoPantalla = ancho();
                int fila = alto();

                /// Se limpia y escribe en la ultima fila con posicionamiento
                /// absoluto para que el aviso no se mezcle con el texto del menu.
                textoEn(1, fila, std::string(anchoPantalla - 1, ' '));
                textoCentrado(
                    fila,
                    recortar(avisoPausa, anchoPantalla - 4));
                std::cout.flush();
                reiniciarDeteccionTamano();

                bool redibujar = false;

                while (true)
                {
                    if (cambioDeTamano())
                    {
                        redibujar = true;
                        break;
                    }

                    if (!_kbhit())
                    {
                        Sleep(50);
                        continue;
                    }

                    int tecla = _getch();

                    if (menuRapido && (tecla == 't' || tecla == 'T'))
                    {
                        Selector::barraLateralGlobal();
                        redibujar = true;
                        break;
                    }

                    return;
                }

                if (!redibujar)
                {
                    return;
                }
            }
        }
        else
        {
            prepararEntrada();
            std::cout << "Presione Enter para continuar . . ." << std::endl;
            std::string linea;
            std::getline(std::cin, linea);
        }
    }

    void mostrarCursor()
    {
        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_CURSOR_INFO info;

        if (GetConsoleCursorInfo(salida, &info))
        {
            info.bVisible = TRUE;
            SetConsoleCursorInfo(salida, &info);
        }
    }

    int ancho()
    {
        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (salida != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(salida, &info))
        {
            int valor = info.srWindow.Right - info.srWindow.Left + 1;
            if (valor >= 20)
            {
                return valor;
            }
        }

        return 80;
    }

    int alto()
    {
        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (salida != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(salida, &info))
        {
            int valor = info.srWindow.Bottom - info.srWindow.Top + 1;
            if (valor >= 10)
            {
                return valor;
            }
        }

        return 25;
    }

    bool cambioDeTamano()
    {
        int anchoActual = ancho();
        int altoActual = alto();

        if (ultimoAncho < 0 || ultimoAlto < 0)
        {
            ultimoAncho = anchoActual;
            ultimoAlto = altoActual;
            return false;
        }

        if (anchoActual != ultimoAncho || altoActual != ultimoAlto)
        {
            ultimoAncho = anchoActual;
            ultimoAlto = altoActual;
            return true;
        }

        return false;
    }

    void reiniciarDeteccionTamano()
    {
        ultimoAncho = ancho();
        ultimoAlto = alto();
    }

    int largoVisible(const std::string& texto)
    {
        std::wstring ancho = aWide(texto);
        if (!ancho.empty())
        {
            return static_cast<int>(ancho.size());
        }
        return static_cast<int>(texto.size());
    }

    std::string recortar(const std::string& texto, int anchoMax)
    {
        if (anchoMax <= 0)
        {
            return "";
        }

        if (largoVisible(texto) <= anchoMax)
        {
            return texto;
        }

        std::wstring ancho = aWide(texto);
        if (ancho.empty())
        {
            return texto.substr(0, anchoMax);
        }

        if (anchoMax <= 3)
        {
            return aUtf8(ancho.substr(0, anchoMax));
        }

        return aUtf8(ancho.substr(0, anchoMax - 3)) + "...";
    }

    void textoEn(int x, int y, const std::string& texto)
    {
        if (x < 1)
        {
            x = 1;
        }
        if (y < 1)
        {
            y = 1;
        }

        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (salida != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(salida, &info))
        {
            x += info.srWindow.Left;
            y += info.srWindow.Top;
        }

        std::cout.flush();
        salidaDirecta = true;

        rlutil::locate(x, y);
        std::cout << texto;
        std::cout.flush();

        salidaDirecta = false;
    }

    void textoDerecha(int y, const std::string& texto)
    {
        int x = ancho() - largoVisible(texto) + 1;
        if (x < 1)
        {
            x = 1;
        }
        textoEn(x, y, texto);
    }

    void textoCentrado(int y, const std::string& texto)
    {
        int x = (ancho() - largoVisible(texto)) / 2 + 1;
        if (x < 1)
        {
            x = 1;
        }
        textoEn(x, y, texto);
    }

    void linea(int y, char caracter)
    {
        textoEn(1, y, std::string(ancho(), caracter));
    }

    void escribirCentrado(const std::string& texto)
    {
        std::string recortado = recortar(texto, ancho() - 2);
        int espacios = (ancho() - largoVisible(recortado)) / 2;
        if (espacios < 0)
        {
            espacios = 0;
        }
        std::cout << std::string(espacios, ' ') << recortado << std::endl;
    }

    void escribirLinea(char caracter)
    {
        std::cout << std::string(ancho(), caracter) << std::endl;
    }

    void pantallaTitulo(const std::string& titulo, const std::string& subtitulo)
    {
        limpiarPantalla();

        int anchoPantalla = ancho();

        /// Se dibuja con posicionamiento absoluto para que el buffer que
        /// centra la salida no vuelva a centrar el titulo (doble centrado).
        linea(1, '=');
        textoCentrado(2, recortar(titulo, anchoPantalla - 4));

        int fila = 3;
        if (!subtitulo.empty())
        {
            textoCentrado(3, recortar(subtitulo, anchoPantalla - 4));
            fila = 4;
        }

        linea(fila, '=');
        textoEn(1, fila + 2, "");
        establecerFilaEntrada(fila + 2);
        reiniciarDeteccionTamano();
    }

    std::string fechaHora()
    {
        std::time_t ahora = std::time(nullptr);
        std::tm* fechaLocal = std::localtime(&ahora);
        if (fechaLocal == nullptr)
        {
            return "";
        }

        char buffer[32];
        std::strftime(buffer, sizeof(buffer), "%d/%m/%Y %H:%M", fechaLocal);
        return std::string(buffer);
    }
}
