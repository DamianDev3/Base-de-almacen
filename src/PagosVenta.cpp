#include "PagosVenta.h"
#include "../include/Formato.h"
#include <string>
#include <iostream>
using namespace std;


PagosVenta::PagosVenta()
{
    _idPago = 0;
    _idVentaGenerada = 0;
    _medioPago = "";
    _subtotalVTA = 0.0;

}

PagosVenta::PagosVenta(int idPago, int idVenta, string medioPago, double subTotal)
{
    _idPago = idPago;
    _idVentaGenerada = idVenta;
    _medioPago = medioPago;
    _subtotalVTA = subTotal;
}


void PagosVenta::setIdPago(int idPago)
{
    _idPago = idPago;
}

void PagosVenta::setIdVTA(int idVenta)
{
    _idVentaGenerada = idVenta;
}

void PagosVenta::setMediodePago(string medioPago)
{
    _medioPago = medioPago;
}

void PagosVenta::setSubtotal(double subTotal)
{
    _subtotalVTA = subTotal;
}


int PagosVenta::getIdPago() const
{
    return _idPago;
}

int PagosVenta::getIdVTA() const
{
    return _idVentaGenerada;
}

string PagosVenta::getMediodePago() const
{
    return _medioPago;
}

double PagosVenta::getSubtotal() const
{
    return _subtotalVTA;
}

void PagosVenta::generarPagodeVenta(Ventas & ventaGenerada)
{
    _idVentaGenerada = ventaGenerada.getIdVenta();
    if (_medioPago.empty())
    {
        _medioPago = "EFECTIVO";
    }
    _subtotalVTA = ventaGenerada.getTotalPagado();

    cout << "Pago de Venta:" << endl;
    cout << "ID de venta: " << _idVentaGenerada << endl;
    cout << "Medio de pago: " << _medioPago << endl;
    cout << "Importe: $" << dinero(_subtotalVTA) << endl;
}

void PagosVenta::pagoVTAgenerado()
{
    cout << " ID de pago : " << _idPago << endl;
    cout << " ID de venta : " << _idVentaGenerada << endl;
    cout << " ---------------------------------------------------------" << endl;
    cout << " Medio de pago : " << _medioPago << endl;
    cout << " Importe       : $" << dinero(_subtotalVTA) << endl;
}
