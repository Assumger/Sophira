#include "aviso.hpp"
#include <gtk4-layer-shell.h>
#include <initializer_list>

GtkWindow* crearVentanaAvisos(GtkApplication* app)
{
    auto* ventana = GTK_WINDOW(gtk_application_window_new(app));
    gtk_layer_init_for_window(ventana);
    gtk_layer_set_namespace(ventana, "sophira-aviso");
    gtk_layer_set_layer(ventana, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_keyboard_mode(ventana, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    for (auto borde : {GTK_LAYER_SHELL_EDGE_BOTTOM, GTK_LAYER_SHELL_EDGE_RIGHT}) {
        gtk_layer_set_anchor(ventana, borde, true);
        gtk_layer_set_margin(ventana, borde, 20);
    }
    gtk_window_set_title(ventana, "Notificaciones de Sophira");
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "aviso");
    
    gtk_window_set_default_size(ventana, 1, 1);
    auto* pila = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_valign(pila, GTK_ALIGN_END);
    gtk_window_set_child(ventana, pila);
    return ventana;
}

GtkWidget* crearTarjetaAviso(const char* titulo, const char* mensaje,
                            const char* aplicacion, GIcon* icono)
{
    auto* tarjeta = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    gtk_widget_add_css_class(GTK_WIDGET(tarjeta), "tarjeta");

    auto* imagen = gtk_image_new();
    gtk_image_set_pixel_size(GTK_IMAGE(imagen), 36);
    gtk_widget_set_valign(imagen, GTK_ALIGN_CENTER);
    gtk_box_append(tarjeta, imagen);

    auto* textos = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 3));
    gtk_widget_set_hexpand(GTK_WIDGET(textos), true);
    gtk_widget_set_valign(GTK_WIDGET(textos), GTK_ALIGN_CENTER);
    gtk_box_append(tarjeta, GTK_WIDGET(textos));

    auto* encabezado = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(encabezado, 0);
    gtk_label_set_max_width_chars(encabezado, 38);
    gtk_label_set_ellipsize(encabezado, PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(GTK_WIDGET(encabezado), true);
    gtk_widget_add_css_class(GTK_WIDGET(encabezado), "titulo");
    gtk_box_append(textos, GTK_WIDGET(encabezado));

    auto* origen = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(origen, 0);
    gtk_label_set_max_width_chars(origen, 38);
    gtk_label_set_ellipsize(origen, PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(GTK_WIDGET(origen), "origenAviso");
    gtk_box_append(textos, GTK_WIDGET(origen));

    auto* cuerpo = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(cuerpo, 0);
    gtk_label_set_wrap(cuerpo, true);
    gtk_label_set_wrap_mode(cuerpo, PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(cuerpo, 38);
    gtk_label_set_lines(cuerpo, 4);
    gtk_label_set_ellipsize(cuerpo, PANGO_ELLIPSIZE_END);
    gtk_box_append(textos, GTK_WIDGET(cuerpo));

    actualizarTarjetaAviso(GTK_WIDGET(tarjeta), titulo, mensaje, aplicacion, icono);
    return GTK_WIDGET(tarjeta);
}

void actualizarTarjetaAviso(GtkWidget* tarjeta, const char* titulo, const char* mensaje,
                            const char* aplicacion, GIcon* icono)
{
    auto* imagen = GTK_IMAGE(gtk_widget_get_first_child(tarjeta));
    auto* textos = gtk_widget_get_last_child(tarjeta);
    auto* encabezado = GTK_LABEL(gtk_widget_get_first_child(textos));
    auto* origen = GTK_LABEL(gtk_widget_get_next_sibling(GTK_WIDGET(encabezado)));
    auto* cuerpo = GTK_LABEL(gtk_widget_get_last_child(textos));

    const char* tituloVisible = *titulo ? titulo : aplicacion;
    gtk_label_set_text(encabezado, tituloVisible);
    gtk_widget_set_visible(GTK_WIDGET(encabezado), *tituloVisible != '\0');

    gtk_label_set_text(origen, aplicacion);
    gtk_widget_set_visible(GTK_WIDGET(origen),
                           *aplicacion && g_strcmp0(aplicacion, tituloVisible) != 0);

    gtk_label_set_text(cuerpo, mensaje);
    gtk_widget_set_visible(GTK_WIDGET(cuerpo), *mensaje != '\0');

    if (icono)
        gtk_image_set_from_gicon(imagen, icono);
    else
        gtk_image_clear(imagen);
    gtk_widget_set_visible(GTK_WIDGET(imagen), icono != nullptr);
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
