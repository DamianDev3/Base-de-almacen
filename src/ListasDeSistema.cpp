#include "ListasDeSistema.h"
#include <iostream>
#include <string>
using namespace std;


ListasDeSistema::ListasDeSistema()
{

    _rolDelsistema = "Sin_rol:";
    _RevisionPrecio = "Sin_revision_precio:";
    _EstadoCompra = "Sin_estado_compra:";
    _direccionStock = "Sin_direccion_stock:";
    _tipoMovimiento = "Sin_tipo_movimiento:";
    _motivoCorreccion = "Sin_motivo_correccion:";
    _medioDePago = "Sin_medio_de_pago:";
    _estadoDeVenta = "Sin_estado_de_venta:";
    _unidadDeMedicion = "Sin_unidad_de_medicion:";
    _siNo = "SI,NO";
}

ListasDeSistema::ListasDeSistema(string rolDeSistema, string revisionPrecio, string estadoCompra, string direccionstock, string tipoMovimiento, string motivoCorreccion, string MediodePago, string EstadoVenta, string unidadMedicion)
{
    _rolDelsistema = rolDeSistema;
    _RevisionPrecio = revisionPrecio;
    _EstadoCompra = estadoCompra;
    _direccionStock = direccionstock;
    _tipoMovimiento = tipoMovimiento;
    _motivoCorreccion = motivoCorreccion;
    _medioDePago = MediodePago;
    _estadoDeVenta = EstadoVenta;
    _unidadDeMedicion = unidadMedicion;
    _siNo = "SI,NO";
}

void ListasDeSistema::setRoldeSistema(string rolSistema)
{
    _rolDelsistema = rolSistema;

}

void ListasDeSistema::setRevicionPrecio(string RevicionPrecio)
{
    _RevisionPrecio = RevicionPrecio;
}

void ListasDeSistema::setEstadoCompra(string estadoCompra)
{
    _EstadoCompra = estadoCompra;
}

void ListasDeSistema::setDirecionstock(string direccionStock)
{
    _direccionStock = direccionStock;
}

void ListasDeSistema::settipoMovimiento(string tipoMovimiento)
{
    _tipoMovimiento = tipoMovimiento;
}

void ListasDeSistema::setmotivoCorreccion(string motivoCorreccion)
{
    _motivoCorreccion = motivoCorreccion;
}

void ListasDeSistema::setMediodePago(string medioPago)
{
    _medioDePago = medioPago;
}

void ListasDeSistema::setEstadodeVenta(string estadoDeVenta)
{
    _estadoDeVenta = estadoDeVenta;
}

void ListasDeSistema::setUnidadMedicion(string UnidadMedicion)
{
    _unidadDeMedicion = UnidadMedicion;
}

void ListasDeSistema::setSiNo(string siNo)
{
    _siNo = siNo;
}

string ListasDeSistema::getRolsistema() const
{
    return _rolDelsistema;
}
string ListasDeSistema::getRevisionPrecio() const
{
    return _RevisionPrecio;
}

string ListasDeSistema::getEstadoCompra() const
{
    return _EstadoCompra;
}

string ListasDeSistema::getDireccionstock() const
{
    return _direccionStock;
}

string ListasDeSistema::getTipoMovimiento() const
{
    return _tipoMovimiento;
}

string ListasDeSistema::getmotivoCorreccion() const
{
    return _motivoCorreccion;
}

string ListasDeSistema::getMediodePago() const
{
    return _medioDePago;
}
string ListasDeSistema::getEstadoVenta() const
{
    return _estadoDeVenta;
}

string ListasDeSistema::getUnidadMedicon() const
{
    return _unidadDeMedicion;
}

string ListasDeSistema::getSiNo() const
{
    return _siNo;
}
