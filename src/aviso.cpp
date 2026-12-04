#include "aviso.hpp"
#include <gtk4-layer-shell.h>
#include <initializer_list>

GtkWindow* crearVentanaAvisos(GtkApplication* app)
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
    gtk_window_set_title(ventana, "Notificaciones de Nyanix");
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "aviso");
    
    gtk_window_set_default_size(ventana, 1, 1);
    auto* pila = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_valign(pila, GTK_ALIGN_END);
    gtk_window_set_child(ventana, pila);
    return ventana;
}

GtkWidget* crearTarjetaAviso(const char* titulo, const char* mensaje)
{
    auto* tarjeta = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
    gtk_widget_add_css_class(GTK_WIDGET(tarjeta), "tarjeta");
    auto* encabezado = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(encabezado, 0);
    gtk_label_set_max_width_chars(encabezado, 38);
    gtk_label_set_ellipsize(encabezado, PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(GTK_WIDGET(encabezado), "titulo");
    gtk_box_append(tarjeta, GTK_WIDGET(encabezado));
    auto* cuerpo = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(cuerpo, 0);
    gtk_label_set_wrap(cuerpo, true);
    gtk_label_set_wrap_mode(cuerpo, PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(cuerpo, 38);
    gtk_label_set_lines(cuerpo, 4);
    gtk_label_set_ellipsize(cuerpo, PANGO_ELLIPSIZE_END);
    gtk_box_append(tarjeta, GTK_WIDGET(cuerpo));
    actualizarTarjetaAviso(GTK_WIDGET(tarjeta), titulo, mensaje);
    return GTK_WIDGET(tarjeta);
}

void actualizarTarjetaAviso(GtkWidget* tarjeta, const char* titulo, const char* mensaje)
{
    auto* encabezado = gtk_widget_get_first_child(tarjeta);
    auto* cuerpo = gtk_widget_get_last_child(tarjeta);
    gtk_label_set_text(GTK_LABEL(encabezado), titulo);
    gtk_label_set_text(GTK_LABEL(cuerpo), mensaje);
    gtk_widget_set_visible(cuerpo, *mensaje != '\0');
}

void mostrarAviso(GtkApplication* app, const char* titulo, const char* mensaje)
{
    auto* ventana = crearVentanaAvisos(app);
    auto* tarjetas = GTK_BOX(gtk_window_get_child(ventana));
    gtk_box_append(tarjetas, crearTarjetaAviso(titulo, mensaje));

    gtk_window_present(ventana);
    g_timeout_add_once(5000, [](gpointer datos) {
        gtk_window_destroy(GTK_WINDOW(datos));
        g_object_unref(datos);
    }, g_object_ref(ventana));
}
