#include <cstdlib>
#include <exception>
#include <iostream>
#include "../include/Menus.h"
#include "../include/Consola.h"
using namespace std;

int main() {
Consola::activarUTF8();
Consola::activarSalidaCentrada();

try
{
    Consola::pantallaCompleta();
    Menus menusito;
    menusito.iniciarSesion();
}
catch (const exception& error)
{
    cout << "ERROR FATAL: " << error.what() << endl;
    Consola::pausa();
    Consola::restaurarPantalla();
    Consola::restaurarSalidaCentrada();
    return 1;
}

Consola::restaurarPantalla();
Consola::restaurarSalidaCentrada();

	return 0;
}