#include "../include/Entrada.h"
#include "../include/Consola.h"

#include <windows.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <conio.h>
using namespace std;

namespace
{
    bool convertirAAncho(const string& texto, wstring& salida)
    {
        salida.clear();
        if (texto.empty())
        {
            return true;
        }

        int largo = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            texto.c_str(),
            static_cast<int>(texto.size()),
            nullptr,
            0);

        if (largo <= 0)
        {
            return false;
        }

        salida.resize(largo);
        int escrito = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            texto.c_str(),
            static_cast<int>(texto.size()),
            &salida[0],
            largo);

        return escrito == largo;
    }

    bool tipoDeCaracter(wchar_t caracter, WORD& tipo)
    {
        return GetStringTypeW(CT_CTYPE1, &caracter, 1, &tipo) != 0;
    }

    bool esSoloDigitos(const string& texto)
    {
        if (texto.empty())
        {
            return false;
        }

        for (char caracter : texto)
        {
            if (caracter < '0' || caracter > '9')
            {
                return false;
            }
        }

        return true;
    }

    string formatearNumero(double valor)
    {
        ostringstream salida;
        salida << fixed << setprecision(2) << valor;
        return salida.str();
    }
}

namespace Entrada
{
    string recortar(const string& texto)
    {
        size_t inicio = texto.find_first_not_of(" \t\r\n");
        if (inicio == string::npos)
        {
            return "";
        }

        size_t fin = texto.find_last_not_of(" \t\r\n");
        return texto.substr(inicio, fin - inicio + 1);
    }

    bool parseEntero(const string& texto, int& valor)
    {
        string limpio = recortar(texto);
        if (!esSoloDigitos(limpio))
        {
            return false;
        }

        try
        {
            size_t consumido = 0;
            long long numero = stoll(limpio, &consumido);
            if (consumido != limpio.size())
            {
                return false;
            }
            if (numero < INT_MIN || numero > INT_MAX)
            {
                return false;
            }

            valor = static_cast<int>(numero);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool parseDecimal(const string& texto, double& valor)
    {
        string limpio = recortar(texto);
        if (limpio.empty())
        {
            return false;
        }

        size_t puntos = 0;
        size_t comas = 0;
        for (char caracter : limpio)
        {
            if (caracter == '.')
            {
                puntos++;
            }
            else if (caracter == ',')
            {
                comas++;
            }
            else if (caracter < '0' || caracter > '9')
            {
                return false;
            }
        }

        string normalizado;

        if (puntos > 0 && comas > 0)
        {
            size_t ultimoPunto = limpio.rfind('.');
            size_t ultimaComa = limpio.rfind(',');
            char separadorDecimal = (ultimoPunto > ultimaComa) ? '.' : ',';
            size_t posicionDecimal = std::max(ultimoPunto, ultimaComa);
            size_t digitosDespues = limpio.size() - posicionDecimal - 1;

            if (digitosDespues < 1 || digitosDespues > 2)
            {
                return false;
            }

            for (char caracter : limpio)
            {
                if (caracter == '.')
                {
                    if (separadorDecimal == '.')
                    {
                        normalizado += '.';
                    }
                }
                else if (caracter == ',')
                {
                    if (separadorDecimal == ',')
                    {
                        normalizado += '.';
                    }
                }
                else
                {
                    normalizado += caracter;
                }
            }
        }
        else if (puntos > 0 || comas > 0)
        {
            char separador = (puntos > 0) ? '.' : ',';
            size_t cantidad = (puntos > 0) ? puntos : comas;

            if (cantidad > 1)
            {
                vector<string> grupos;
                size_t inicio = 0;

                while (true)
                {
                    size_t posicion = limpio.find(separador, inicio);
                    if (posicion == string::npos)
                    {
                        grupos.push_back(limpio.substr(inicio));
                        break;
                    }

                    grupos.push_back(limpio.substr(inicio, posicion - inicio));
                    inicio = posicion + 1;
                }

                if (grupos.size() < 2 ||
                    grupos[0].empty() ||
                    grupos[0].size() > 3 ||
                    !esSoloDigitos(grupos[0]))
                {
                    return false;
                }

                normalizado = grupos[0];
                for (size_t i = 1; i < grupos.size(); i++)
                {
                    if (grupos[i].size() != 3 || !esSoloDigitos(grupos[i]))
                    {
                        return false;
                    }
                    normalizado += grupos[i];
                }
            }
            else
            {
                size_t posicion = limpio.find(separador);
                size_t digitosAntes = posicion;
                size_t digitosDespues = limpio.size() - posicion - 1;

                if (digitosAntes == 0)
                {
                    return false;
                }

                if (digitosDespues == 1 || digitosDespues == 2)
                {
                    normalizado = limpio;
                    normalizado[posicion] = '.';
                }
                else if (digitosDespues == 3 && digitosAntes <= 3 &&
                         !(digitosAntes == 1 && limpio[0] == '0'))
                {
                    normalizado = limpio.substr(0, posicion) + limpio.substr(posicion + 1);
                }
                else
                {
                    return false;
                }
            }
        }
        else
        {
            normalizado = limpio;
        }

        if (normalizado.empty())
        {
            return false;
        }

        size_t puntosNormalizados = 0;
        for (char caracter : normalizado)
        {
            if (caracter == '.')
            {
                puntosNormalizados++;
                if (puntosNormalizados > 1)
                {
                    return false;
                }
            }
            else if (caracter < '0' || caracter > '9')
            {
                return false;
            }
        }

        try
        {
            size_t consumido = 0;
            double numero = stod(normalizado, &consumido);
            if (consumido != normalizado.size() || !std::isfinite(numero))
            {
                return false;
            }

            valor = numero;
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool parseEan(const string& texto, string& ean)
    {
        string limpio = recortar(texto);
        if (limpio.size() < 8 || limpio.size() > 14)
        {
            return false;
        }

        for (char caracter : limpio)
        {
            if (caracter < '0' || caracter > '9')
            {
                return false;
            }
        }

        ean = limpio;
        return true;
    }

    bool esNombrePersonaValido(const string& texto)
    {
        string limpio = recortar(texto);
        if (limpio.empty())
        {
            return false;
        }

        wstring ancho;
        if (!convertirAAncho(limpio, ancho))
        {
            return false;
        }

        bool tieneLetra = false;
        for (wchar_t caracter : ancho)
        {
            WORD tipo = 0;
            if (!tipoDeCaracter(caracter, tipo))
            {
                return false;
            }

            if (tipo & C1_ALPHA)
            {
                tieneLetra = true;
                continue;
            }
            if (caracter == L' ')
            {
                continue;
            }
            if (caracter == L'\'' || caracter == L'-' || caracter == L'.' || caracter == 0x2019)
            {
                continue;
            }

            return false;
        }

        return tieneLetra;
    }

    bool esNombreCatalogoValido(const string& texto)
    {
        string limpio = recortar(texto);
        if (limpio.empty())
        {
            return false;
        }

        wstring ancho;
        if (!convertirAAncho(limpio, ancho))
        {
            return false;
        }

        bool tieneLetra = false;
        for (wchar_t caracter : ancho)
        {
            WORD tipo = 0;
            if (!tipoDeCaracter(caracter, tipo))
            {
                return false;
            }

            if (tipo & C1_ALPHA)
            {
                tieneLetra = true;
                continue;
            }
            if (caracter == L' ')
            {
                continue;
            }
            if (tipo & C1_PUNCT)
            {
                continue;
            }

            return false;
        }

        return tieneLetra;
    }

    bool esTextoLibreValido(const string& texto)
    {
        if (texto.empty())
        {
            return true;
        }

        wstring ancho;
        if (!convertirAAncho(texto, ancho))
        {
            return false;
        }

        for (wchar_t caracter : ancho)
        {
            WORD tipo = 0;
            if (!tipoDeCaracter(caracter, tipo))
            {
                return false;
            }
            if (tipo & C1_CNTRL)
            {
                return false;
            }
        }

        return true;
    }

    bool leerNombrePersona(const string& mensaje, string& valor, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                cout << "Este campo no puede quedar vacio." << endl;
                continue;
            }

            if (!esNombrePersonaValido(limpio))
            {
                cout << "El nombre solo puede tener letras, espacios, apostrofes, guiones y puntos (sin numeros)." << endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerNombreCatalogo(const string& mensaje, string& valor)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (limpio.empty())
            {
                cout << "Este campo no puede quedar vacio." << endl;
                continue;
            }

            if (!esNombreCatalogoValido(limpio))
            {
                cout << "El nombre solo puede tener letras, espacios y signos de puntuacion (sin numeros)." << endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerTextoLibre(const string& mensaje, string& valor, bool obligatorio, const string& porDefecto, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                if (obligatorio)
                {
                    cout << "Este campo no puede quedar vacio." << endl;
                    continue;
                }

                valor = porDefecto;
                return true;
            }

            if (!esTextoLibreValido(limpio))
            {
                cout << "El texto contiene caracteres no permitidos." << endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerEntero(const string& mensaje, int& valor, int minimo, int maximo, bool permitirVacio)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (limpio.empty() && permitirVacio)
            {
                return true;
            }

            if (limpio.empty())
            {
                cout << "Ingrese un numero entero." << endl;
                continue;
            }

            int numero = 0;
            if (!parseEntero(limpio, numero))
            {
                cout << "Ingrese solo numeros enteros (sin letras ni decimales)." << endl;
                continue;
            }

            if (numero < minimo || numero > maximo)
            {
                cout << "El valor debe estar entre " << minimo << " y " << maximo << "." << endl;
                continue;
            }

            valor = numero;
            return true;
        }
    }

    bool leerDecimal(const string& mensaje, double& valor, double minimo, double maximo, bool permitirVacio)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (limpio.empty() && permitirVacio)
            {
                return true;
            }

            if (limpio.empty())
            {
                cout << "Ingrese un numero." << endl;
                continue;
            }

            double numero = 0.0;
            if (!parseDecimal(limpio, numero))
            {
                cout << "Ingrese un numero valido (puede usar coma o punto, hasta 2 decimales)." << endl;
                continue;
            }

            if (numero < minimo || numero > maximo)
            {
                cout << "El valor debe estar entre "
                          << formatearNumero(minimo) << " y "
                          << formatearNumero(maximo) << "." << endl;
                continue;
            }

            valor = numero;
            return true;
        }
    }

    bool leerEan(const string& mensaje, string& ean, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            cout << mensaje;
            cout.flush();

            string linea;
            if (!getline(cin, linea))
            {
                return false;
            }

            string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                cout << "El EAN no puede quedar vacio." << endl;
                continue;
            }

            string normalizado;
            if (!parseEan(limpio, normalizado))
            {
                cout << "El EAN debe tener entre 8 y 14 digitos y solo puede contener numeros." << endl;
                continue;
            }

            ean = normalizado;
            return true;
        }
    }
    string leerPassword(const string& mensaje)
    {
        cout << mensaje;
        cout.flush();
        string contrasena;
        int ch;
        while (true)
        {
            ch = _getch();
            if (ch == 13)
            {
                cout << endl;
                break;
            }
            if (ch == 8)
            {
                if (!contrasena.empty())
                {
                    contrasena.pop_back();
                    _putch('\b');
                    _putch(' ');
                    _putch('\b');
                }
                continue;
            }
            if (ch == 0|| ch == 224)
            {
                _getch();
                continue; 
            }

            if (ch >= 32 && ch <=126)
            {
                contrasena.push_back(static_cast<int>(ch));
                _putch('*');
            }



            /////TERMINA EL WHILE
            }
            return contrasena;
    }

}
