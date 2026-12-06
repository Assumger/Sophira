#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>
#include "aviso.hpp"
#include "servicioAvisos.hpp"
#include "reloj.hpp"
#include "panel/panel.hpp"
#include "panel/ajustes.hpp"
#include "espacios.hpp"
#include "bateria.hpp"
#include "volumen.hpp"

static void mostrarIndicadorNivel(GtkApplication* app, bool brillo, const Nivel& estado)
{
    const int porcentaje = estado.porcentaje;
    auto* ventana = GTK_WINDOW(gtk_application_window_new(app));
    gtk_layer_init_for_window(ventana);
    gtk_layer_set_namespace(ventana, "indicadorNivel");
    gtk_layer_set_layer(ventana, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_anchor(ventana, GTK_LAYER_SHELL_EDGE_RIGHT, true);
    gtk_layer_set_margin(ventana, GTK_LAYER_SHELL_EDGE_RIGHT, 14);
    gtk_layer_set_exclusive_zone(ventana, -1);
    gtk_layer_set_keyboard_mode(ventana, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    gtk_window_set_decorated(ventana, false);
    gtk_window_set_default_size(ventana, 1, 1);
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "indicadorNivel");

    auto* capsula = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 7));
    gtk_widget_add_css_class(GTK_WIDGET(capsula), "capsulaNivel");
    const char* nombreIcono = "display-brightness-symbolic";
    if (!brillo) {
        nombreIcono = estado.silenciado ? "audio-volume-muted-symbolic"
                                        : "audio-volume-medium-symbolic";
    }
    auto* icono = gtk_image_new_from_icon_name(nombreIcono);
    gtk_image_set_pixel_size(GTK_IMAGE(icono), 16);
    gtk_widget_set_halign(icono, GTK_ALIGN_CENTER);
    gtk_box_append(capsula, icono);

    auto* nivel = GTK_PROGRESS_BAR(gtk_progress_bar_new());
    gtk_orientable_set_orientation(GTK_ORIENTABLE(nivel), GTK_ORIENTATION_VERTICAL);
    gtk_progress_bar_set_inverted(nivel, true);
    gtk_progress_bar_set_fraction(nivel, MIN(porcentaje, 100) / 100.0);
    gtk_widget_set_halign(GTK_WIDGET(nivel), GTK_ALIGN_CENTER);
    gtk_box_append(capsula, GTK_WIDGET(nivel));

    g_autofree char* texto = g_strdup_printf("%d%%", porcentaje);
    gtk_box_append(capsula, gtk_label_new(texto));

    gtk_window_set_child(ventana, GTK_WIDGET(capsula));
    gtk_window_present(ventana);

    g_timeout_add_once(4000, [](gpointer datos) {
        gtk_window_destroy(GTK_WINDOW(datos));
        g_object_unref(datos);
    }, g_object_ref(ventana));
}

static void abrirBarra(GtkApplication* app, GtkWidget* botonHistorial)
{
    auto* barra = GTK_WINDOW(gtk_application_window_new(app));

    gtk_layer_init_for_window(barra);
    gtk_layer_set_namespace(barra, "nyanixShell");
    gtk_layer_set_layer(barra, GTK_LAYER_SHELL_LAYER_TOP);
    gtk_layer_set_keyboard_mode(barra, GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_TOP, true);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_LEFT, true);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_RIGHT, true);

    // dejo que niri reserve lo que mida la barra
    gtk_layer_auto_exclusive_zone_enable(barra);

    gtk_widget_add_css_class(GTK_WIDGET(barra), "barra");
    auto* contenido = GTK_CENTER_BOX(gtk_center_box_new());
    auto* espacio = crearIndicadorEspacio();
    auto* reloj = crearMenuReloj(crearReloj());

    gtk_center_box_set_start_widget(contenido, espacio);
    gtk_center_box_set_center_widget(contenido, reloj);

    auto* derecha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    if (botonHistorial)
        gtk_box_append(GTK_BOX(derecha), botonHistorial);
    gtk_box_append(GTK_BOX(derecha), crearIndicadorVolumen());
    gtk_box_append(GTK_BOX(derecha), crearIndicadorBateria());
    gtk_center_box_set_end_widget(contenido, derecha);
    
    gtk_window_set_child(barra, GTK_WIDGET(contenido));
    gtk_window_present(barra);
}

struct Opciones {
    gboolean prueba = FALSE;
    gboolean escuchar = FALSE;
    gboolean probarVolumen = FALSE;
    gboolean probarBrillo = FALSE;
    bool fallo = false;
};

static void activar(GtkApplication* app, gpointer datos)
{
    auto* estilo = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(estilo, "/nyanix/shell/estilos.css");
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(), GTK_STYLE_PROVIDER(estilo),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );
    g_object_unref(estilo);
    auto& opciones = *static_cast<Opciones*>(datos);
    if (opciones.probarVolumen || opciones.probarBrillo) {
        const bool brillo = opciones.probarBrillo;
        g_autoptr(GError) error = nullptr;
        auto nivel = consultarNivelActual(brillo, &error);
        if (!nivel) {
            g_printerr("%s\n", error->message);
            opciones.fallo = true;
            return;
        }

        mostrarIndicadorNivel(app, brillo, *nivel);
        return;
    }
    if (opciones.prueba && !opciones.escuchar) {
        mostrarAviso(app, "Batería baja", "Queda un 20 % de batería.");
        return;
    }

    GtkWidget* botonHistorial = nullptr;
    g_autoptr(GError) error = nullptr;
    if (!iniciarServicioAvisos(app, &error, opciones.escuchar ? nullptr : &botonHistorial)) {
        g_printerr("%s\n", error->message);
        opciones.fallo = opciones.escuchar;
    } else if (opciones.escuchar) {
        g_print("Nyanix ya recibe avisos en este bus.\n");
    }

    if (!opciones.escuchar)
        abrirBarra(app, botonHistorial);

}

int main(int argc, char* argv[])
{
    if (!gtk_init_check() || !gtk_layer_is_supported()) {
        g_printerr("Abre la barra dentro de tu sesión de Niri.\n");
        return 1;
    }

    auto* app = gtk_application_new(nullptr, G_APPLICATION_NON_UNIQUE);
    Opciones modo;
    const GOptionEntry opciones[] = {
        {"probarVolumen", 0, 0, G_OPTION_ARG_NONE, &modo.probarVolumen,
         "Muestra el volumen actual de la salida de audio", nullptr},
        {"probarBrillo", 0, 0, G_OPTION_ARG_NONE, &modo.probarBrillo,
         "Muestra el brillo actual de la pantalla", nullptr},
        {"prueba-aviso", 0, 0, G_OPTION_ARG_NONE, &modo.prueba,
         "Muestra una tarjeta de notificación de prueba", nullptr},
        {"escuchar-avisos", 0, 0, G_OPTION_ARG_NONE, &modo.escuchar,
         "Recibe notificaciones por D-Bus sin abrir la barra", nullptr},
        {}
    };
    g_application_add_main_option_entries(G_APPLICATION(app), opciones);
    g_signal_connect(app, "activate", G_CALLBACK(activar), &modo);

    int resultado = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return modo.fallo ? 1 : resultado;
}
