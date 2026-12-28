#include "CajaDiaria.h"
#include "../include/GestorBaseDatos.h"
#include "../include/Selector.h"
#include "../include/Consola.h"
#include <iostream>
using namespace std;

////////Completar la carga de datos de la caja diaria y lograr que se guarden los datos en la base de datos
/////Finalizar la eleccion de la apertura de la caja y hacer la opcion de cierre de caja
////// definir el comportamiento de esta
////// hacer todos los calculos necesarios para asegurar el funcionamiento de la caja
////// y hacer el archivo que explique el funcionamiento de la caja para ale
CajaDiaria::CajaDiaria()
{
    _idDecaja = 0;
    _responsable = "Sin_usuario";
    _fechaDeapertura = "Sin_fecha_apertura";
    _fechaDecierre = "Sin_fecha_cierre";
    _motivo = "Sin_motivo";
    _estadoDecaja = false;
    _saldoInicial = 0.0;
    _recaudacionDelDia = 0.0;
}

CajaDiaria::CajaDiaria(int idCaja,string responsable,string fechaApertura,string fechaCierre,string motivoVta, bool estadoCaja, double saldoInicial,double recaudacionDIa)
{
    _idDecaja = idCaja;
    _responsable = responsable;
    _fechaDeapertura = fechaApertura;
    _fechaDecierre = fechaCierre;
    _estadoDecaja = estadoCaja;
    _saldoInicial = saldoInicial;
    _recaudacionDelDia = recaudacionDIa;
    _motivo = motivoVta;
}

void CajaDiaria::setIdCaja(int idCaja)
{
    
    _idDecaja = idCaja;
}

void CajaDiaria::setResponsable(std::string resposabidlidad)
{
    _responsable = resposabidlidad;
}

void CajaDiaria::setFechaApertura(std::string fechaApertura)
{
    _fechaDeapertura = fechaApertura;
}

void CajaDiaria::setfechaCierre(std::string fechaCierre)
{
    _fechaDecierre = fechaCierre;
}

void CajaDiaria::setEstadoCaja(bool estadoCaja)
{
    _estadoDecaja = estadoCaja;
}

void CajaDiaria::setSaldoInicial(double saldoInicial)
{
    _saldoInicial = saldoInicial;
}

void CajaDiaria::setRecudacionDia(double recuadacionDia)
{
    _recaudacionDelDia = recuadacionDia;
}

void CajaDiaria::setMotivo(std::string motivoVta)
{
    _motivo = motivoVta;
}

int CajaDiaria::getIdCaja()
{
return _idDecaja;
}

std::string CajaDiaria::getResponsable()
{
return _responsable;
}

std::string CajaDiaria::getFechaApertura()
{
return _fechaDeapertura;
}

std::string CajaDiaria::getFechaCierre()
{
return _fechaDecierre;
}

std::string CajaDiaria::getMotivo()
{
return _motivo;
}

bool CajaDiaria::getEstadoCaja()
{
return _estadoDecaja;
}

double CajaDiaria::getSaldoInicial()
{
return _saldoInicial;
}

double CajaDiaria::getRecaudacionDia()
{
return _recaudacionDelDia;
}

void CajaDiaria::AperturaCaja()
{
/////DAR A EL USUARIO LA OPCION DE CUANDO ABRIR LA CAJA
///// establecer un monto de inicio y guardar los registro en la base de datos
/////  funcional pero todavia no aplicable

int opcion = Selector::elegirOpcion(
    "¿Ejecutar la apertura de caja?",
    {
        {1, "Si"},
        {0, "No"}
    });
    if (opcion == 1)
    {
        setEstadoCaja(true);
    }
    else
    {
        return;
    }

}

void CajaDiaria::registroDeCaja()
{

    GestorBaseDatos datosCaja;
    Consola::limpiarPantalla();
    
        for (auto &ciclado : datosCaja.datosVentas())
        {
            
        }
        system("pause");
        

    
}

