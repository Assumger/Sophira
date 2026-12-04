#include "aviso.hpp"
#include <gtk4-layer-shell.h>
#include <initializer_list>

void mostrarAviso(GtkApplication* app, const char* titulo, const char* mensaje)
{
    auto* ventana = GTK_WINDOW(gtk_application_window_new(app));
    gtk_layer_init_for_window(ventana);
    gtk_layer_set_namespace(ventana, "nyanix-aviso");
    gtk_layer_set_layer(ventana, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_keyboard_mode(ventana, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    for (auto borde : {GTK_LAYER_SHELL_EDGE_BOTTOM, GTK_LAYER_SHELL_EDGE_RIGHT}) {
        gtk_layer_set_anchor(ventana, borde, true);
        gtk_layer_set_margin(ventana, borde, 20);
    }
    gtk_window_set_title(ventana, titulo);
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "aviso");

    auto* tarjeta = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
    gtk_widget_add_css_class(GTK_WIDGET(tarjeta), "tarjeta");
    auto* encabezado = GTK_LABEL(gtk_label_new(titulo));
    gtk_label_set_xalign(encabezado, 0);
    gtk_widget_add_css_class(GTK_WIDGET(encabezado), "titulo");
    gtk_box_append(tarjeta, GTK_WIDGET(encabezado));
    auto* cuerpo = GTK_LABEL(gtk_label_new(mensaje));
    gtk_label_set_xalign(cuerpo, 0);
    gtk_label_set_wrap(cuerpo, true);
    gtk_box_append(tarjeta, GTK_WIDGET(cuerpo));

    gtk_window_set_child(ventana, GTK_WIDGET(tarjeta));
    gtk_window_present(ventana);
    g_timeout_add_once(5000, [](gpointer datos) {
        gtk_window_destroy(GTK_WINDOW(datos));
        g_object_unref(datos);
    }, g_object_ref(ventana));
}
