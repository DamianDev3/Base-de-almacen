#pragma once
#include <string>
class CajaDiaria
{
public:
    CajaDiaria();
    CajaDiaria(int, std::string,std::string,std::string,std::string,bool,double, double);
    void setIdCaja(int);
    void setResponsable(std::string);
    void setFechaApertura(std::string);
    void setfechaCierre(std::string);
    void setEstadoCaja(bool);
    void setSaldoInicial( double);
    void setRecudacionDia( double);
    void setMotivo(std::string);
    
    int getIdCaja();
    std::string getResponsable();
    std::string getFechaApertura();
    std::string getFechaCierre();
    std::string getMotivo();
    bool getEstadoCaja();
     double getSaldoInicial();
     double getRecaudacionDia();



     void guardarDatosCaja();
     void AperturaCaja();////encargado de abrir caja
     void cierreCaja();///// cierre de caja
     void registroDeCaja();///// movimientos de la caja
     void totalCajaXdia(); //// recaudacion por dia

private:
//////Desarrollar
int _idDecaja;
std::string _responsable;
std::string _fechaDeapertura;
std::string _fechaDecierre;
std::string _motivo;
bool _estadoDecaja;
 double _saldoInicial;
double _recaudacionDelDia;

};

