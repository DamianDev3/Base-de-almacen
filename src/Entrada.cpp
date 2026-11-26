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

namespace
{
    bool convertirAAncho(const std::string& texto, std::wstring& salida)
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

    bool esSoloDigitos(const std::string& texto)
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

    std::string formatearNumero(double valor)
    {
        std::ostringstream salida;
        salida << std::fixed << std::setprecision(2) << valor;
        return salida.str();
    }
}

namespace Entrada
{
    std::string recortar(const std::string& texto)
    {
        size_t inicio = texto.find_first_not_of(" \t\r\n");
        if (inicio == std::string::npos)
        {
            return "";
        }

        size_t fin = texto.find_last_not_of(" \t\r\n");
        return texto.substr(inicio, fin - inicio + 1);
    }

    bool parseEntero(const std::string& texto, int& valor)
    {
        std::string limpio = recortar(texto);
        if (!esSoloDigitos(limpio))
        {
            return false;
        }

        try
        {
            size_t consumido = 0;
            long long numero = std::stoll(limpio, &consumido);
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

    bool parseDecimal(const std::string& texto, double& valor)
    {
        std::string limpio = recortar(texto);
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

        std::string normalizado;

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
                std::vector<std::string> grupos;
                size_t inicio = 0;

                while (true)
                {
                    size_t posicion = limpio.find(separador, inicio);
                    if (posicion == std::string::npos)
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
            double numero = std::stod(normalizado, &consumido);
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

    bool parseEan(const std::string& texto, std::string& ean)
    {
        std::string limpio = recortar(texto);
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

    bool esNombrePersonaValido(const std::string& texto)
    {
        std::string limpio = recortar(texto);
        if (limpio.empty())
        {
            return false;
        }

        std::wstring ancho;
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

    bool esNombreCatalogoValido(const std::string& texto)
    {
        std::string limpio = recortar(texto);
        if (limpio.empty())
        {
            return false;
        }

        std::wstring ancho;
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

    bool esTextoLibreValido(const std::string& texto)
    {
        if (texto.empty())
        {
            return true;
        }

        std::wstring ancho;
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

    bool leerNombrePersona(const std::string& mensaje, std::string& valor, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                std::cout << "Este campo no puede quedar vacio." << std::endl;
                continue;
            }

            if (!esNombrePersonaValido(limpio))
            {
                std::cout << "El nombre solo puede tener letras, espacios, apostrofes, guiones y puntos (sin numeros)." << std::endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerNombreCatalogo(const std::string& mensaje, std::string& valor)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (limpio.empty())
            {
                std::cout << "Este campo no puede quedar vacio." << std::endl;
                continue;
            }

            if (!esNombreCatalogoValido(limpio))
            {
                std::cout << "El nombre solo puede tener letras, espacios y signos de puntuacion (sin numeros)." << std::endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerTextoLibre(const std::string& mensaje, std::string& valor, bool obligatorio, const std::string& porDefecto, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                if (obligatorio)
                {
                    std::cout << "Este campo no puede quedar vacio." << std::endl;
                    continue;
                }

                valor = porDefecto;
                return true;
            }

            if (!esTextoLibreValido(limpio))
            {
                std::cout << "El texto contiene caracteres no permitidos." << std::endl;
                continue;
            }

            valor = limpio;
            return true;
        }
    }

    bool leerEntero(const std::string& mensaje, int& valor, int minimo, int maximo, bool permitirVacio)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (limpio.empty() && permitirVacio)
            {
                return true;
            }

            if (limpio.empty())
            {
                std::cout << "Ingrese un numero entero." << std::endl;
                continue;
            }

            int numero = 0;
            if (!parseEntero(limpio, numero))
            {
                std::cout << "Ingrese solo numeros enteros (sin letras ni decimales)." << std::endl;
                continue;
            }

            if (numero < minimo || numero > maximo)
            {
                std::cout << "El valor debe estar entre " << minimo << " y " << maximo << "." << std::endl;
                continue;
            }

            valor = numero;
            return true;
        }
    }

    bool leerDecimal(const std::string& mensaje, double& valor, double minimo, double maximo, bool permitirVacio)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (limpio.empty() && permitirVacio)
            {
                return true;
            }

            if (limpio.empty())
            {
                std::cout << "Ingrese un numero." << std::endl;
                continue;
            }

            double numero = 0.0;
            if (!parseDecimal(limpio, numero))
            {
                std::cout << "Ingrese un numero valido (puede usar coma o punto, hasta 2 decimales)." << std::endl;
                continue;
            }

            if (numero < minimo || numero > maximo)
            {
                std::cout << "El valor debe estar entre "
                          << formatearNumero(minimo) << " y "
                          << formatearNumero(maximo) << "." << std::endl;
                continue;
            }

            valor = numero;
            return true;
        }
    }

    bool leerEan(const std::string& mensaje, std::string& ean, bool permitirCeroCancelar)
    {
        while (true)
        {
            Consola::prepararEntrada();
            std::cout << mensaje;
            std::cout.flush();

            std::string linea;
            if (!std::getline(std::cin, linea))
            {
                return false;
            }

            std::string limpio = recortar(linea);
            if (permitirCeroCancelar && limpio == "0")
            {
                return false;
            }

            if (limpio.empty())
            {
                std::cout << "El EAN no puede quedar vacio." << std::endl;
                continue;
            }

            std::string normalizado;
            if (!parseEan(limpio, normalizado))
            {
                std::cout << "El EAN debe tener entre 8 y 14 digitos y solo puede contener numeros." << std::endl;
                continue;
            }

            ean = normalizado;
            return true;
        }
    }
}
