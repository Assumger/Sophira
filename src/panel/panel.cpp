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

void volverAlCalendario(GtkWidget* panel, gpointer datos)
{
    recargarEstilo(panel);
    auto* paginas = GTK_STACK(datos);
    auto* calendario = gtk_stack_get_child_by_name(paginas, "calendario");
    g_autoptr(GDateTime) hoy = g_date_time_new_now_local();
    gtk_calendar_set_date(GTK_CALENDAR(calendario), hoy);
    gtk_stack_set_visible_child(paginas, calendario);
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

    auto* paginas = GTK_STACK(gtk_stack_new());
    gtk_stack_add_titled(paginas, gtk_calendar_new(), "calendario", "Calendario");
    gtk_stack_add_titled(paginas, crearPaginaConexiones(), "conexiones", "Conexiones");
    gtk_stack_add_titled(paginas, crearPaginaAjustes(), "ajustes", "Audio y pantalla");
    gtk_widget_set_hexpand(GTK_WIDGET(paginas), true);

    auto* lateral = gtk_stack_sidebar_new();
    gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(lateral), paginas);
    auto* cuerpo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_box_append(GTK_BOX(cuerpo), lateral);
    gtk_box_append(GTK_BOX(cuerpo), GTK_WIDGET(paginas));
    gtk_popover_set_child(GTK_POPOVER(panel), cuerpo);
    g_signal_connect(panel, "show", G_CALLBACK(volverAlCalendario), paginas);
    return boton;
}

