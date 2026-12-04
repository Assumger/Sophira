#pragma once

#include <gtk/gtk.h>

GtkWindow* crearVentanaAvisos(GtkApplication* app);
GtkWidget* crearTarjetaAviso(const char* titulo, const char* mensaje);
void actualizarTarjetaAviso(GtkWidget* tarjeta, const char* titulo, const char* mensaje);
void mostrarAviso(GtkApplication* app, const char* titulo, const char* mensaje);
