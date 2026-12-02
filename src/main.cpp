#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>
#include "reloj.hpp"
#include "espacios.hpp"
#include "bateria.hpp"
#include "volumen.hpp"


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
        
        .barra .espacios label {
            padding: 3px 10px;
        }

        .barra .espacios .actual {
            color: #ffffff;
            box-shadow: inset 0 -2px #dedede;
        }
        .barra .espacios button {
            min-width: 0;
            min-height: 0;
            padding: 0;
            border-radius: 0;
        }

        .barra .espacios button:hover {
            background-color: #303030;
        }
    )");
    gtk_style_context_add_provider_for_display(
        gtk_widget_get_display(GTK_WIDGET(barra)),
        GTK_STYLE_PROVIDER(estilo),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );
    g_object_unref(estilo);

    auto* contenido = GTK_CENTER_BOX(gtk_center_box_new());
    auto* espacio = crearIndicadorEspacio();
    auto* reloj = crearReloj();

    gtk_center_box_set_start_widget(contenido, espacio);
    gtk_center_box_set_center_widget(contenido, reloj);

    auto* derecha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(derecha), crearIndicadorVolumen());
    gtk_box_append(GTK_BOX(derecha), crearIndicadorBateria());
    gtk_center_box_set_end_widget(contenido, derecha);
    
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