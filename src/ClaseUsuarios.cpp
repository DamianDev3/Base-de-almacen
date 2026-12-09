#include "../include/ClaseUsuarios.h"
#include "../include/GestorBaseDatos.h"
#include "../include/Selector.h"
#include "../include/Entrada.h"
#include "../include/Consola.h"
#include <iostream>
#include <cstring>
#include <string>

using namespace std; 

ClaseUsuarios ClaseUsuarios::_usuarioLogeado;

 ClaseUsuarios::ClaseUsuarios()
{
    _idUsuario = 0;
    _nombreUsuario = "Usuario_sin_nombre";
    _rolUsuario = "Usuario_sin_rol";
    _apellidoUsuario = "Usuario_sin_apellido";
}
ClaseUsuarios::ClaseUsuarios(int idUsuario,const string& nombreUsuario,const string& rolUsuario, const string& password)
{
    _idUsuario = idUsuario;
    _nombreUsuario = nombreUsuario;
    _apellidoUsuario = "Usuario_sin_apellido";
    _rolUsuario = rolUsuario;
    _password = password;

} 
void ClaseUsuarios::setIdUsuario(int idUser)
{
    _idUsuario = idUser;
}

void ClaseUsuarios::setNombreUsuario(string nombreUser)
{
    _nombreUsuario = nombreUser;
}
void ClaseUsuarios::setApellidoUsuario(string apellidoUser)
{
    _apellidoUsuario = apellidoUser;
}
void ClaseUsuarios::setUsuarioLogeado(const ClaseUsuarios & usuarioLogeado)
{
 _usuarioLogeado = usuarioLogeado;
}
void ClaseUsuarios::setRolUsuario(string rolUser)
{
    _rolUsuario = rolUser;
}

void ClaseUsuarios::setPassword(string passwordUser)
{
    _password = passwordUser;
}
int ClaseUsuarios::getIdUsuario() const
{
    return _idUsuario;

}
string ClaseUsuarios::getNombreUsuario() const
{
    return _nombreUsuario;
}
string ClaseUsuarios::getApellidoUsuario() const
{
    return _apellidoUsuario;
}
string ClaseUsuarios::getRolUsuario() const
{
    return _rolUsuario;
}

string ClaseUsuarios::getPassword() const
{
    return _password;
}
const ClaseUsuarios ClaseUsuarios::getUsuarioLogeado()
{
return _usuarioLogeado;
}

void ClaseUsuarios::cargaDeUsuario()
{
    ClaseUsuarios usuarioActual = ClaseUsuarios::getUsuarioLogeado();
    if (usuarioActual.getRolUsuario() != "ADMINISTRADOR")
    {
        cout << "======= USUARIO INVALIDO =======" << endl;
        cout << "Solo un ADMINISTRADOR puede dar de alta usuarios." << endl;
        cout << "Usuario: " << usuarioActual.getNombreUsuario() << endl;
        cout << "Rol: " << usuarioActual.getRolUsuario() << endl;
        cout << "================================" << endl;
        Consola::pausa();
        return;
    }

    int opcion = Selector::elegirOpcion("Alta de usuario - Rol del nuevo usuario",
    {
        {1, "Administrador"},
        {2, "Logistica"},
        {3, "Vendedor"},
        {0, "Cancelar"}
    });

    if (opcion == Selector::CANCELADO || opcion == 0)
    {
        cout << "Alta de usuario cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (opcion == 1)
    {
        _rolUsuario = "ADMINISTRADOR";
    }
    else if (opcion == 2)
    {
        _rolUsuario = "LOGISTICA";
    }
    else
    {
        _rolUsuario = "VENDEDOR";
    }

    Selector::pantallaSeccion("ALTA DE USUARIO", "Rol: " + _rolUsuario);

    if (!Entrada::leerNombrePersona("Nombre del usuario: ", _nombreUsuario))
    {
        cout << "Sin entrada. Alta de usuario cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (!Entrada::leerNombrePersona("Apellido del usuario: ", _apellidoUsuario))
    {
        cout << "Sin entrada. Alta de usuario cancelada." << endl;
        Consola::pausa();
        return;
    }

    if (!Entrada::leerTextoLibre("Contrasena del usuario: ", _password, true, ""))
    {
        cout << "Sin entrada. Alta de usuario cancelada." << endl;
        Consola::pausa();
        return;
    }

    string confirmacion;
    while (true)
    {
        if (!Entrada::leerTextoLibre("Repita la contrasena: ", confirmacion, true, ""))
        {
            cout << "Sin entrada. Alta de usuario cancelada." << endl;
            Consola::pausa();
            return;
        }

        if (confirmacion == _password)
        {
            break;
        }

        cout << "Las contrasenas no coinciden. Intente de nuevo." << endl;
    }

    GestorBaseDatos altaUsuario;
    altaUsuario.AltaDeUsuario(_nombreUsuario, _apellidoUsuario, _rolUsuario, _password);

    Consola::pausa();
}

