#pragma once
#include <string>
#include <vector>
#include <utility>

namespace Selector
{
    const int CANCELADO = -1;

    const int TECLA_FIN       = -100;
    const int TECLA_ARRIBA    = -101;
    const int TECLA_ABAJO     = -102;
    const int TECLA_IZQUIERDA = -103;
    const int TECLA_DERECHA   = -104;
    const int TECLA_ENTER     = -105;
    const int TECLA_ESCAPE    = -106;
    const int TECLA_PGUP      = -107;
    const int TECLA_PGDOWN    = -108;
    const int TECLA_REDIMENSION = -109;

    bool hayConsola();

    int leerTecla();

    int elegirOpcion(const std::string& titulo,const std::vector<std::pair<int, std::string>>& opciones);

    int pantallaSeccion(const std::string& titulo,
                        const std::string& ayuda = "");

    bool confirmar(const std::string& pregunta, bool porDefecto = false);

    int elegirDeLista(const std::string& titulo,
                      const std::vector<std::pair<int, std::string>>& items);
    int barraLateral(const std::string& titulo,
                     const std::vector<std::pair<int, std::string>>& opciones,
                     const std::vector<std::string>& resumen = {});

    int barraLateralOverlay(const std::string& titulo,
                            const std::vector<std::pair<int, std::string>>& opciones);

    int barraLateralGlobal();

    void establecerMenuRapido(bool habilitado);
    bool menuRapidoHabilitado();
    void colorResaltado(bool activo);
  void pruebaPantalla();
}
