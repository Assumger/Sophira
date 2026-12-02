#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>

static gboolean actualizarReloj(gpointer datos)
{
    auto* reloj = GTK_LABEL(datos);
    auto* ahora = g_date_time_new_now_local();
    auto* hora = g_date_time_format(ahora, "%H:%M");
    gtk_label_set_text(reloj, hora);
    auto* fecha = g_date_time_format(ahora, "%A, %d/%m/%Y");
    gtk_widget_set_tooltip_text(GTK_WIDGET(reloj), fecha);
    g_free(fecha);

    const int segundos = g_date_time_get_second(ahora);
    const int milisegundos = g_date_time_get_microsecond(ahora) / 1000;
    const guint espera = (60 - segundos) * 1000 - milisegundos;

    g_free(hora);
    g_date_time_unref(ahora);

    // El temporizador que nos llamó termina al evolver G_SOURCE_REMOVE.
    g_object_steal_data(G_OBJECT(reloj), "temporizador");
    const guint siguiente = g_timeout_add(espera, actualizarReloj, reloj);

    g_object_set_data_full(
        G_OBJECT(reloj), "temporizador", GUINT_TO_POINTER(siguiente),
        [](gpointer id) { g_source_remove(GPOINTER_TO_UINT(id)); }
    );

    return G_SOURCE_REMOVE;
}

static void abrirBarra(GtkApplication* app, gpointer)
{
    auto* barra = GTK_WINDOW(gtk_application_window_new(app));

    gtk_layer_init_for_window(barra);
    gtk_layer_set_namespace(barra, "nyanixShell");
    gtk_layer_set_layer(barra, GTK_LAYER_SHELL_LAYER_TOP);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_TOP, true);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_LEFT, true);
    gtk_layer_set_anchor(barra, GTK_LAYER_SHELL_EDGE_RIGHT, true);

    // dejo que niri reserve lo que mida la barra
    gtk_layer_auto_exclusive_zone_enable(barra);

    gtk_widget_add_css_class(GTK_WIDGET(barra), "barra");
    auto* estilo = gtk_css_provider_new();
    gtk_css_provider_load_from_string(estilo, R"(
        window.barra {
            background-color: #161616;
            color: #ededed;
        }

        .barra label {
            font-family: Inter, sans-serif;
            font-size: 13px;
            font-weight: 600;
            padding: 4px 12px;
        }
    )");
    gtk_style_context_add_provider_for_display(
        gtk_widget_get_display(GTK_WIDGET(barra)),
        GTK_STYLE_PROVIDER(estilo),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );
    g_object_unref(estilo);

    auto* contenido = GTK_CENTER_BOX(gtk_center_box_new());
    auto* nombre = gtk_label_new("Nyanix");
    auto* reloj = gtk_label_new(nullptr);
    actualizarReloj(reloj);

    gtk_center_box_set_start_widget(contenido, nombre);
    gtk_center_box_set_center_widget(contenido, reloj);
    gtk_window_set_child(barra, GTK_WIDGET(contenido));
    gtk_window_present(barra);
}

int main(int argc, char* argv[])
{
    if (!gtk_init_check() || !gtk_layer_is_supported()) {
        g_printerr("Abre la barra dentro de tu sesión de Niri.\n");
        return 1;
    }

    auto* app = gtk_application_new(nullptr, G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(abrirBarra), nullptr);

    int resultado = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return resultado;
}