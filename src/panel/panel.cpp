#include "panel.hpp"
#include "conexiones.hpp"
#include "ajustes.hpp"
#include <glib-unix.h>
#include <signal.h>

namespace {

gboolean recargarEstilo(gpointer datos)
{
    auto* pantalla = gtk_widget_get_display(GTK_WIDGET(datos));
    auto* estilo = GTK_CSS_PROVIDER(g_object_get_data(G_OBJECT(pantalla), "nyanix-estilo-panel"));
    g_autofree char* ruta = g_build_filename(g_get_user_config_dir(), "nyanix", "panel.css", nullptr);
    if (g_file_test(ruta, G_FILE_TEST_IS_REGULAR))
        gtk_css_provider_load_from_path(estilo, ruta);
    else
        gtk_css_provider_load_from_resource(estilo, "/nyanix/shell/panel/panel.css");
    return G_SOURCE_CONTINUE;
}

void mostrarFechaActual(GtkWidget* panel, gpointer datos)
{
    recargarEstilo(panel);
    auto* calendario = GTK_CALENDAR(datos);
    g_autoptr(GDateTime) hoy = g_date_time_new_now_local();
    gtk_calendar_set_date(calendario, hoy);
}

void cargarEstilo(GdkDisplay* pantalla)
{
    if (g_object_get_data(G_OBJECT(pantalla), "nyanix-estilo-panel"))
        return;

    auto* css = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(css, "/nyanix/shell/panel/panel.css");
    gtk_style_context_add_provider_for_display(
        pantalla, GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    g_object_set_data_full(G_OBJECT(pantalla), "nyanix-estilo-panel", css, g_object_unref);
}

} // namespace

GtkWidget* crearMenuReloj(GtkWidget* reloj)
{
    auto* boton = gtk_menu_button_new();
    gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(boton), false);
    gtk_menu_button_set_child(GTK_MENU_BUTTON(boton), reloj);
    gtk_widget_add_css_class(boton, "reloj-panel");

    auto* panel = gtk_popover_new();
    gtk_popover_set_has_arrow(GTK_POPOVER(panel), false);
    gtk_widget_add_css_class(panel, "panel-nyanix");
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(boton), panel);
    cargarEstilo(gtk_widget_get_display(boton));
    // Así puedo probar el CSS con el panel abierto.
    const guint senal = g_unix_signal_add(SIGUSR2, recargarEstilo, panel);
    g_object_set_data_full(G_OBJECT(panel), "senalRecarga", GUINT_TO_POINTER(senal),
        [](gpointer dato) { g_source_remove(GPOINTER_TO_UINT(dato)); });

    auto* controles = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_widget_set_valign(GTK_WIDGET(controles), GTK_ALIGN_START);
    gtk_widget_set_size_request(GTK_WIDGET(controles), 248, -1);

    auto* conexiones = crearPaginaConexiones();
    //gtk_widget_set_halign(conexiones, GTK_ALIGN_START);
    gtk_box_append(controles, conexiones);
    gtk_box_append(controles, crearPaginaAjustes());
    auto* captura = gtk_button_new_from_icon_name("camera-photo-symbolic");
    gtk_widget_set_halign(captura, GTK_ALIGN_END);
    gtk_widget_add_css_class(captura, "botonCaptura");
    gtk_widget_set_tooltip_text(captura, "Tomar captura de pantalla");
    gtk_accessible_update_property(GTK_ACCESSIBLE(captura),
        GTK_ACCESSIBLE_PROPERTY_LABEL, "Tomar captura de pantalla", -1);

    g_signal_connect(captura, "clicked", G_CALLBACK(+[](GtkButton*, gpointer datos) {
        auto* panel = GTK_POPOVER(datos);
        gtk_popover_popdown(panel);
        gdk_display_sync(gtk_widget_get_display(GTK_WIDGET(panel)));

        g_autoptr(GError) error = nullptr;
        if (!g_spawn_command_line_async("niri msg action screenshot", &error))
            g_warning("No pude abrir la captura de pantalla: %s", error->message);
    }), panel);

    gtk_box_append(controles, captura);

    auto* calendario = gtk_calendar_new();
    gtk_widget_set_valign(calendario, GTK_ALIGN_START);

    auto* cuerpo = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14));
    gtk_box_append(cuerpo, GTK_WIDGET(controles));
    gtk_box_append(cuerpo, calendario);
    gtk_popover_set_child(GTK_POPOVER(panel), GTK_WIDGET(cuerpo));
    g_signal_connect(panel, "show", G_CALLBACK(mostrarFechaActual), calendario);
    return boton;
}

