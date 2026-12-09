#pragma once
#include <string>

namespace Entrada
{
    std::string recortar(const std::string& texto);

    bool parseEntero(const std::string& texto, int& valor);
    bool parseDecimal(const std::string& texto, double& valor);
    bool parseEan(const std::string& texto, std::string& ean);

    bool esNombrePersonaValido(const std::string& texto);
    bool esNombreCatalogoValido(const std::string& texto);
    bool esTextoLibreValido(const std::string& texto);

    bool leerNombrePersona(const std::string& mensaje, std::string& valor, bool permitirCeroCancelar = false);
    bool leerNombreCatalogo(const std::string& mensaje, std::string& valor);
    bool leerTextoLibre(const std::string& mensaje, std::string& valor, bool obligatorio, const std::string& porDefecto = "", bool permitirCeroCancelar = false);

    bool leerEntero(const std::string& mensaje, int& valor, int minimo, int maximo, bool permitirVacio = false);
    bool leerDecimal(const std::string& mensaje, double& valor, double minimo, double maximo, bool permitirVacio = false);
    bool leerEan(const std::string& mensaje, std::string& ean, bool permitirCeroCancelar = false);
    std::string leerPassword(const std::string& mensaje);
}
