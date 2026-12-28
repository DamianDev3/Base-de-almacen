#include "FechayHora.h"
#include <ctime>
#include <cstring>
#include <iostream>
#include <string>
#include <Consola.h>
#include <Selector.h>

using namespace std;

FechayHora::FechayHora(std::string fecha, std::string hora,  std::string fechaSQL, std::string horaSQL)
{
    _fecha = fecha;
    _hora = hora;
    _fechaSQL = fechaSQL;
    _horaSQL = horaSQL;
}

FechayHora::FechayHora()
{
    _fecha = "01/01/1900";
    _hora = "00:00:00";
    _fechaSQL = "1900-01-01";
    _horaSQL = "00:00:00";
}

void FechayHora::setFecha(std::string fecha)
{
    _fecha = fecha;
}

void FechayHora::setHora(std::string hora)
{
    _hora = hora;
}

void FechayHora::setFechaSQL(std::string fechaSQL)
{
    _fechaSQL = fechaSQL;
}

void FechayHora::setHoraSQL(std::string horaSQL)
{
    _horaSQL = horaSQL;
}

std::string FechayHora::getFecha()
{
return _fecha;
}

std::string FechayHora::getHora()
{
return _hora;
}

std::string FechayHora::getFechaSQL()
{
return _fechaSQL;
}

std::string FechayHora::getHoraSQL()
{
    return _horaSQL;
}

std::string FechayHora::getFechaHoraSQL()
{
    return _fechaSQL + " " + _horaSQL;
}

std::string FechayHora::getFechaHoraFormateada()
{
    return _fecha + " " + _hora;
}

void FechayHora::actualizarAhora()
{
    std::time_t ahora = std::time(nullptr);
    std::tm* fechaLocal = std::localtime(&ahora);

    if (fechaLocal == nullptr)
    {
        _fecha = "";
        _hora = "";
        _fechaSQL = "";
        _horaSQL = "";
        return;
    }

    char buferFecha[16];
    char buferHora[16];
    char buferFechaSQL[16];
    char buferHoraSQL[16];

    if (std::strftime(buferFecha, sizeof(buferFecha), "%d/%m/%Y", fechaLocal) == 0 ||
        std::strftime(buferHora, sizeof(buferHora), "%H:%M:%S", fechaLocal) == 0 ||
        std::strftime(buferFechaSQL, sizeof(buferFechaSQL), "%Y-%m-%d", fechaLocal) == 0 ||
        std::strftime(buferHoraSQL, sizeof(buferHoraSQL), "%H:%M:%S", fechaLocal) == 0)
    {
        _fecha = "";
        _hora = "";
        _fechaSQL = "";
        _horaSQL = "";
        return;
    }

    _fecha = buferFecha;
    _hora = buferHora;
    _fechaSQL = buferFechaSQL;
    _horaSQL = buferHoraSQL;
}

void FechayHora::cargarHora()
{
    Consola::limpiarPantalla();
    actualizarAhora();

    cout << "Fecha:" << _fecha << endl;
    cout << "Hora:" << _hora << endl;

    Consola::pausa();
}

void FechayHora::mostrarFecha()
{
    cout << getFecha() << " " << getHora() << endl;
}

//////TERMINAR