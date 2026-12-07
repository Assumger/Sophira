#pragma once

#include <gtk/gtk.h>
#include <optional>

struct Nivel {
    int porcentaje;
    bool silenciado = false;
};

struct Ajuste {
    const char* titulo;
    const char* nombreIcono;
    int minimo;
    GSubprocess* (*ejecutar)(GSubprocessLauncher*, const char* porcentaje, GError**);
    std::optional<Nivel> (*interpretar)(const char*);
};

GtkWidget* crearDeslizante(const Ajuste& ajuste);
