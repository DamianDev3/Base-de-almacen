#pragma once
#include <string>

namespace Consola
{
    bool activarUTF8();
    void pantallaCompleta();
    void restaurarPantalla();
    void activarSalidaCentrada();
    void restaurarSalidaCentrada();
    void limpiarPantalla();
    void pausa();
    void prepararEntrada();
    void establecerFilaEntrada(int fila);
    bool cambioDeTamano();
    void reiniciarDeteccionTamano();
    void mostrarCursor();
    int ancho();
    int alto();
    int largoVisible(const std::string& texto);
    std::string recortar(const std::string& texto, int anchoMax);
    void textoEn(int x, int y, const std::string& texto);
    void textoDerecha(int y, const std::string& texto);
    void textoCentrado(int y, const std::string& texto);
    void linea(int y, char caracter = '=');
    void escribirCentrado(const std::string& texto);
    void escribirLinea(char caracter = '=');
    void pantallaTitulo(const std::string& titulo, const std::string& subtitulo = "");
    std::string fechaHora();
}
