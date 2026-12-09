#pragma once
#include <iostream>
#include <string>
using namespace std;
class Categorias 
{
    public:
    Categorias();
    Categorias(int, string, bool);
    int getIdCategoria();
    string getNombreCategoria();
    bool getEstadoCategoria();
    void setIdCategoria(int);
    void setNombreCategoria(string);
    void setEstadoCategoria(bool);
    void listaCategorias();

    private:
    int _idCategoria;
    string _nombreCategoria;
    bool _estadoCategoria;
};
