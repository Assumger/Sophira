#pragma once

#include "deslizante.hpp"

GtkWidget* crearPaginaAjustes();
std::optional<Nivel> consultarNivelActual(bool brillo, GError** error);
