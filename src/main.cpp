#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>
#include "aviso.hpp"
#include "servicioAvisos.hpp"
#include "reloj.hpp"
#include "panel/panel.hpp"
#include "panel/conexiones.hpp"
#include "panel/ajustes.hpp"
#include "espacios.hpp"
#include "bateria.hpp"
#include "volumen.hpp"
#include "lanzador.hpp"

static void mostrarIndicadorNivel(GtkApplication* app, bool brillo, const Nivel& estado)
{
    static guint idVentana = 0;
    static guint temporizador = 0;
    static GtkImage* icono = nullptr;
    static GtkProgressBar* nivel = nullptr;
    static GtkLabel* texto = nullptr;

    auto* ventana = idVentana ? gtk_application_get_window_by_id(app, idVentana) : nullptr;

    if (!ventana) {
        ventana = GTK_WINDOW(gtk_application_window_new(app));
        idVentana = gtk_application_window_get_id(GTK_APPLICATION_WINDOW(ventana));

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

        icono = GTK_IMAGE(gtk_image_new());
        gtk_image_set_pixel_size(icono, 16);
        gtk_widget_set_halign(GTK_WIDGET(icono), GTK_ALIGN_CENTER);
        gtk_box_append(capsula, GTK_WIDGET(icono));

        nivel = GTK_PROGRESS_BAR(gtk_progress_bar_new());
        gtk_orientable_set_orientation(GTK_ORIENTABLE(nivel), GTK_ORIENTATION_VERTICAL);
        gtk_progress_bar_set_inverted(nivel, true);
        gtk_widget_set_halign(GTK_WIDGET(nivel), GTK_ALIGN_CENTER);
        gtk_box_append(capsula, GTK_WIDGET(nivel));

        texto = GTK_LABEL(gtk_label_new(nullptr));
        gtk_box_append(capsula, GTK_WIDGET(texto));
        gtk_window_set_child(ventana, GTK_WIDGET(capsula));
    }

    const char* nombreIcono = "display-brightness-symbolic";
    if (!brillo) {
        nombreIcono = estado.silenciado ? "audio-volume-muted-symbolic"
                                        : "audio-volume-medium-symbolic";
    }

    gtk_image_set_from_icon_name(icono, nombreIcono);
    gtk_progress_bar_set_fraction(nivel, MIN(estado.porcentaje, 100) / 100.0);
    g_autofree char* porcentaje = g_strdup_printf("%d%%", estado.porcentaje);
    gtk_label_set_text(texto, porcentaje);

    if (!gtk_widget_get_visible(GTK_WIDGET(ventana)))
        gtk_window_present(ventana);

    if (temporizador)
        g_source_remove(temporizador);

    temporizador = g_timeout_add_full(G_PRIORITY_DEFAULT, 4000, [](gpointer datos) -> gboolean {
        temporizador = 0;
        idVentana = 0;
        gtk_window_destroy(GTK_WINDOW(datos));
        return G_SOURCE_REMOVE;
    }, g_object_ref(ventana), g_object_unref);
}
struct LecturaIndicador {
    bool brillo;
    std::optional<Nivel> nivel;
};

static void solicitarIndicador(GtkApplication* app, bool brillo)
{
    static bool leyendo = false;
    static std::optional<bool> pendiente;

    if (leyendo) {
        pendiente = brillo;
        return;
    }

    leyendo = true;
    g_application_hold(G_APPLICATION(app));

    auto* tarea = g_task_new(app, nullptr, [](GObject* origen, GAsyncResult* resultado, gpointer) {
        auto* app = GTK_APPLICATION(origen);
        auto* tarea = G_TASK(resultado);
        auto* lectura = static_cast<LecturaIndicador*>(g_task_get_task_data(tarea));
        g_autoptr(GError) error = nullptr;
        leyendo = false;

        if (!g_task_propagate_boolean(tarea, &error)) {
            g_printerr("%s\n", error->message);
        } else if (!pendiente.has_value() || *pendiente == lectura->brillo) {
            mostrarIndicadorNivel(app, lectura->brillo, *lectura->nivel);
        }

        if (pendiente.has_value()) {
            const bool siguienteBrillo = *pendiente;
            pendiente.reset();
            solicitarIndicador(app, siguienteBrillo);
        }

        g_application_release(G_APPLICATION(app));
    }, nullptr);

    g_task_set_task_data(tarea, new LecturaIndicador{brillo, {}}, [](gpointer datos) {
        delete static_cast<LecturaIndicador*>(datos);
    });

    g_task_run_in_thread(tarea, [](GTask* tarea, gpointer, gpointer datos, GCancellable*) {
        auto* lectura = static_cast<LecturaIndicador*>(datos);
        GError* error = nullptr;
        lectura->nivel = consultarNivelActual(lectura->brillo, &error);

        if (lectura->nivel)
            g_task_return_boolean(tarea, true);
        else
            g_task_return_error(tarea, error);
    });

    g_object_unref(tarea);
}

static void alPedirIndicador(GSimpleAction* accion, GVariant*, gpointer datos)
{
    const char* nombre = g_action_get_name(G_ACTION(accion));
    solicitarIndicador(GTK_APPLICATION(datos), g_str_equal(nombre, "mostrarBrillo"));
}
static void mostrarModulo(GtkApplication* app, GtkWidget* contenido, GtkAlign posicion)
{
    auto* ventana = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_decorated(ventana, false);
    gtk_window_set_default_size(ventana, 1, 1);
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "barra");

    gtk_layer_init_for_window(ventana);
    gtk_layer_set_namespace(ventana, "sophira");
    gtk_layer_set_layer(ventana, GTK_LAYER_SHELL_LAYER_TOP);
    gtk_layer_set_keyboard_mode(ventana, GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);
    gtk_layer_set_anchor(ventana, GTK_LAYER_SHELL_EDGE_TOP, true);
    gtk_layer_set_margin(ventana, GTK_LAYER_SHELL_EDGE_TOP, 1);

    if (posicion == GTK_ALIGN_CENTER) {
        gtk_layer_set_margin(ventana, GTK_LAYER_SHELL_EDGE_BOTTOM, 1);
        gtk_layer_auto_exclusive_zone_enable(ventana);
    } else {
        const auto borde = posicion == GTK_ALIGN_START
            ? GTK_LAYER_SHELL_EDGE_LEFT : GTK_LAYER_SHELL_EDGE_RIGHT;
        gtk_layer_set_anchor(ventana, borde, true);
        gtk_layer_set_margin(ventana, borde, 12);
        gtk_layer_set_exclusive_zone(ventana, -1);
    }

    gtk_widget_set_size_request(contenido, -1, 28);
    gtk_window_set_child(ventana, contenido);
    gtk_window_present(ventana);
}

static void abrirBarra(GtkApplication* app, GtkWidget* botonHistorial)
{
    mostrarModulo(app, crearIndicadorEspacio(), GTK_ALIGN_START);
    mostrarModulo(app, crearMenuReloj(crearReloj()), GTK_ALIGN_CENTER);

    auto* indicadores = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(indicadores, "indicadoresBarra");
    gtk_box_append(GTK_BOX(indicadores), crearIndicadorWifi());
    gtk_box_append(GTK_BOX(indicadores), crearIndicadorVolumen());
    gtk_box_append(GTK_BOX(indicadores), crearIndicadorBateria());

    auto* derecha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_append(GTK_BOX(derecha), indicadores);
    if (botonHistorial)
        gtk_box_append(GTK_BOX(derecha), botonHistorial);

    mostrarModulo(app, derecha, GTK_ALIGN_END);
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
    if (gtk_application_get_windows(app))
        return;

    auto* estilo = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(estilo, "/sophira/shell/estilos.css");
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
        g_print("Sophira ya recibe avisos en este bus.\n");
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
    g_signal_connect(app, "handle-local-options",
        G_CALLBACK(+[](GApplication* aplicacion, GVariantDict*, gpointer datos) -> gint {
            const auto& modo = *static_cast<Opciones*>(datos);

            if (!modo.prueba && !modo.escuchar && !modo.probarVolumen && !modo.probarBrillo) {
                g_application_set_application_id(aplicacion, "io.github.Assumger.Sophira");
                g_application_set_flags(aplicacion, G_APPLICATION_DEFAULT_FLAGS);
            }

            return -1;
        }), &modo);

    const GActionEntry acciones[] = {
        {"mostrarVolumen", alPedirIndicador},
        {"mostrarBrillo", alPedirIndicador},
        {"abrirLanzador", abrirLanzador},
    };

    g_action_map_add_action_entries(G_ACTION_MAP(app), acciones,
                                    G_N_ELEMENTS(acciones), app);
    g_signal_connect(app, "activate", G_CALLBACK(activar), &modo);

    int resultado = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return modo.fallo ? 1 : resultado;
}
