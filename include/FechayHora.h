#pragma once
#include <string>

class FechayHora
{
public:
    FechayHora(std::string, std::string, std::string = "", std::string = "");
    FechayHora();
    void setFecha(std::string);
    void setHora(std::string);
    void setFechaSQL(std::string);
    void setHoraSQL (std::string);
    std::string getFecha();
    std::string getHora();
    std::string getFechaSQL();
    std::string getHoraSQL();
    std::string getFechaHoraSQL();
    std::string getFechaHoraFormateada();

    void actualizarAhora();
    void cargarHora();
    void mostrarFecha();

private:
    std::string _fecha; 
    std::string _hora;
    std::string _fechaSQL;
    std::string _horaSQL;
};

