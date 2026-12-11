#include "panel.hpp"
#include "conexiones.hpp"
#include "ajustes.hpp"
#include <glib-unix.h>
#include <signal.h>

namespace {

gboolean recargarEstilo(gpointer datos)
{
    auto* pantalla = gtk_widget_get_display(GTK_WIDGET(datos));
    auto* estilo = GTK_CSS_PROVIDER(g_object_get_data(G_OBJECT(pantalla), "sophira-estilo-panel"));
    g_autofree char* ruta = g_build_filename(g_get_user_config_dir(), "sophira", "panel.css", nullptr);
    if (g_file_test(ruta, G_FILE_TEST_IS_REGULAR))
        gtk_css_provider_load_from_path(estilo, ruta);
    else
        gtk_css_provider_load_from_resource(estilo, "/sophira/shell/panel/panel.css");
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
    if (g_object_get_data(G_OBJECT(pantalla), "sophira-estilo-panel"))
        return;

    auto* css = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(css, "/sophira/shell/panel/panel.css");
    gtk_style_context_add_provider_for_display(
        pantalla, GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    g_object_set_data_full(G_OBJECT(pantalla), "sophira-estilo-panel", css, g_object_unref);
}
void aplicarApariencia(GtkToggleButton* boton, GtkCssProvider* paleta)
{
    const bool claro = !gtk_toggle_button_get_active(boton);
    const char* accion = claro ? "Cambiar a modo oscuro" : "Cambiar a modo claro";

    if (claro)
        gtk_css_provider_load_from_resource(paleta, "/sophira/shell/panel/modoClaro.css");
    else
        gtk_css_provider_load_from_string(paleta, "");

    g_object_set(gtk_settings_get_default(), "gtk-interface-color-scheme",
                 claro ? GTK_INTERFACE_COLOR_SCHEME_LIGHT : GTK_INTERFACE_COLOR_SCHEME_DARK,
                 nullptr);

    gtk_button_set_icon_name(GTK_BUTTON(boton),
        claro ? "display-brightness-symbolic" : "weather-clear-night-symbolic");
    gtk_widget_set_tooltip_text(GTK_WIDGET(boton), accion);
    gtk_accessible_update_property(GTK_ACCESSIBLE(boton),
        GTK_ACCESSIBLE_PROPERTY_LABEL, "Modo oscuro", -1);
}

GtkWidget* crearBotonApariencia()
{
    auto* boton = GTK_TOGGLE_BUTTON(gtk_toggle_button_new());
    gtk_widget_add_css_class(GTK_WIDGET(boton), "accionPanel");

    auto* paleta = gtk_css_provider_new();
    gtk_style_context_add_provider_for_display(
        gtk_widget_get_display(GTK_WIDGET(boton)), GTK_STYLE_PROVIDER(paleta),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 2);
    g_object_set_data_full(G_OBJECT(boton), "paletaClara", paleta, g_object_unref);

    g_autofree char* ruta = g_build_filename(
        g_get_user_config_dir(), "sophira", "apariencia", nullptr);
    g_autofree char* guardado = nullptr;
    g_file_get_contents(ruta, &guardado, nullptr, nullptr);
    gtk_toggle_button_set_active(boton, g_strcmp0(guardado, "claro") != 0);
    aplicarApariencia(boton, paleta);

    g_signal_connect(boton, "toggled", G_CALLBACK(+[](
        GtkToggleButton* boton, gpointer datos) {
        aplicarApariencia(boton, GTK_CSS_PROVIDER(datos));

        g_autofree char* carpeta = g_build_filename(
            g_get_user_config_dir(), "sophira", nullptr);
        g_autofree char* archivo = g_build_filename(carpeta, "apariencia", nullptr);
        const char* modo = gtk_toggle_button_get_active(boton) ? "oscuro" : "claro";
        g_autoptr(GError) error = nullptr;

        if (g_mkdir_with_parents(carpeta, 0700) != 0)
            g_warning("No pude crear la carpeta de preferencias de Sophira.");
        else if (!g_file_set_contents(archivo, modo, -1, &error))
            g_warning("No pude guardar la apariencia: %s", error->message);
    }), paleta);

    return GTK_WIDGET(boton);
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
    gtk_widget_add_css_class(panel, "panel-sophira");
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
    gtk_widget_add_css_class(captura, "accionPanel");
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

    auto* acciones = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    gtk_box_set_homogeneous(acciones, true);

    auto* silenciar = gtk_toggle_button_new();
    gtk_button_set_icon_name(GTK_BUTTON(silenciar), "list-remove-symbolic");
    gtk_widget_add_css_class(silenciar, "accionPanel");
    gtk_widget_set_tooltip_text(silenciar, "No molestar");
    gtk_accessible_update_property(GTK_ACCESSIBLE(silenciar),
        GTK_ACCESSIBLE_PROPERTY_LABEL, "No molestar", -1);
    gtk_actionable_set_action_name(GTK_ACTIONABLE(silenciar), "app.noMolestar");

    gtk_box_append(acciones, silenciar);
    gtk_box_append(acciones, crearBotonApariencia());
    gtk_box_append(acciones, captura);
    gtk_box_append(controles, GTK_WIDGET(acciones));

    auto* calendario = gtk_calendar_new();
    gtk_widget_set_valign(calendario, GTK_ALIGN_START);

    auto* cuerpo = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14));
    gtk_box_append(cuerpo, GTK_WIDGET(controles));
    gtk_box_append(cuerpo, calendario);
    gtk_popover_set_child(GTK_POPOVER(panel), GTK_WIDGET(cuerpo));
    g_signal_connect(panel, "show", G_CALLBACK(mostrarFechaActual), calendario);
    return boton;
}

